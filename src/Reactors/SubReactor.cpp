#include "Reactors/SubReactor.hpp"
#include <arpa/inet.h>
#include "log/Logger.hpp"
#include "db/mysql_connectionPool.hpp"

namespace Reactors
{

    SubReactor::SubReactor(const std::string &root_dir)
        : sub_loop_(),
          connections_(),
          pending_fds_(),
          queue_mutex_(),
          cpu_thread_pool_(std::make_shared<WorkStealingPool>()),
          root_dir_(root_dir)
    {
    }

    SubReactor::~SubReactor()
    {
        Stop();
    }

    // 启动子Reactor的事件循环
    void SubReactor::Start()
    {
        sub_loop_.Run();
    }

    // 停止子Reactor的事件循环
    void SubReactor::Stop()
    {
        // stop_.store(true, std::memory_order_release);
        // 停止事件循环
        sub_loop_.Stop();
        // 唤醒可能阻塞的工作线程
        // io_task_queue_.enqueue(IoTask{nullptr, -1});
        // cpu_task_queue_.enqueue(CpuTask{nullptr, -1});
        // 等待工作线程结束
        cpu_thread_pool_->Stop();
    }

    size_t SubReactor::GetConnectionCount() const
    {
        return connection_count_.load(std::memory_order_acquire);
    }

    void SubReactor::AddConnection(int client_fd, const sockaddr_in &addr)
    {
        // LOG_INFO << "SubReactor::AddConnection: adding connection fd=" << client_fd
        //           << " from " << inet_ntoa(addr.sin_addr) << ":" << ntohs(addr.sin_port);

        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            pending_fds_.emplace(client_fd, addr);
        }

        sub_loop_.QueueInLoop([this]()
                              { HandlePendingConnections(); });
    }

    // 处理待处理的连接
    void SubReactor::HandlePendingConnections()
    {
        std::queue<std::pair<int, sockaddr_in>> pending_fds;
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            pending_fds.swap(pending_fds_);
        }

        while (!pending_fds.empty())
        {
            auto [fd, addr] = pending_fds.front();
            pending_fds.pop();
            CreateConnection(fd, addr);
        }
    }

    // 为新连接创建处理逻辑
    void SubReactor::CreateConnection(int fd, const sockaddr_in &addr)
    {
        auto conn = std::make_shared<TcpConnection>(fd, addr);

        // 重置解析器状态
        conn->parser.Reset();
        conn->read_buffer.clear();
        // 注册读事件
        // sub_loop_.AddEvent(fd, EventType::Read, [this, conn]()
        //                    { OnRead(conn); });
        sub_loop_.UpdateChannel(fd, EventLoop::EventType::kReadEvent, std::bind(&SubReactor::OnRead, this, conn));

        connections_[fd] = conn;
        connection_count_.fetch_add(1, std::memory_order_release);
    }

    // 读事件处理
    void SubReactor::OnRead(TcpConnectionPtr conn)
    {
        char buff[4096];
        int nread = read(conn->fd, buff, sizeof(buff));

        //std::cerr << "OnRead: Read " << nread << " bytes from fd " << conn->fd << std::endl;

        if (nread <= 0)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                //std::cerr << "OnRead: read would block or again from fd: " << conn->fd << std::endl;
                return;
            }

            //std::cerr << "OnRead: read error, closing connection fd: " << conn->fd << std::endl;
            CloseConnection(conn);
            return;
        }

        // 将新读取的数据追加到缓冲区
        conn->read_buffer.append(buff, nread);

        // 输出读取到的原始数据（前200个字符）
        string raw_data(conn->read_buffer.c_str(), std::min(conn->read_buffer.size(), static_cast<size_t>(200)));
        //std::cerr << "OnRead: Raw data (first 200 chars): " << raw_data << std::endl;

        // 解析HTTP请求 - 使用累积的缓冲区数据
        //std::cerr << "OnRead: Starting HTTP parsing" << std::endl;
        if (!conn->parser.Parse(conn->read_buffer.c_str(), conn->read_buffer.size(), conn->request))
        {
            //std::cerr << "OnRead: HTTP parsing failed!" << std::endl;
            SendErrorResponse(conn);
            return;
        }

        // 检查是否解析完成
        if (conn->parser.HasError())
        {
            //std::cerr << "OnRead: HTTP parser has error!" << std::endl;
            SendErrorResponse(conn);
            return;
        }

        if (!conn->parser.NeedMoreData())
        {
            // 请求解析完成，处理请求
            //std::cerr << "OnRead: HTTP request parsed completely, calling OnHttpRequest" << std::endl;

            // 清除已解析的数据
            size_t parsed_bytes = conn->parser.GetParsedBytes();
            if (parsed_bytes > 0 && parsed_bytes <= conn->read_buffer.size())
            {
                conn->read_buffer.erase(0, parsed_bytes);
            }

            // 重置解析器状态，为下一个请求做准备
            conn->parser.Reset();

            OnHttpRequest(conn);
        }
        else
        {
            //std::cerr << "OnRead: Need more data for complete HTTP request" << std::endl;
            //std::cerr << "OnRead: Current buffer size: " << conn->read_buffer.size() << " bytes" << std::endl;
            //std::cerr << "OnRead: Parsed bytes: " << conn->parser.GetParsedBytes() << " bytes" << std::endl;
        }
    }

    // http请求处理
    void SubReactor::OnHttpRequest(TcpConnectionPtr conn)
    {
        // LOG_DEBUG << "OnHttpRequest start";
        // LOG_TRACE << "conn ptr: " << conn.get();
        // LOG_TRACE << "conn use_count: " << conn.use_count();
        //  快速解析头部，分类任务

        if (IsIoTask(conn->request))
        {
            //std::cerr << "OnHttpRequest io : " << conn->request.GetPath() << std::endl;
            // LOG_DEBUG << "IsIoTask: true";
            //  IO任务，直接在事件循环中处理
            sub_loop_.QueueInLoop([this, conn]()
                                  {
                                      // LOG_TRACE << "QueueInLoop lambda start";
                                      // LOG_TRACE << "conn ptr in lambda: " << conn.get();
                                      // LOG_TRACE << "conn use_count in lambda: " << conn.use_count();

                                      // 直接调用ProcessIoTask协程函数，它会返回一个Coroutine对象
                                      auto coro = ProcessIoTask(conn);
                                      // LOG_TRACE << "coro created";
                                      coro.resume();
                                      // LOG_TRACE << "coro resumed";

                                      // 注意：Coroutine对象是局部变量，会在函数结束时被销毁
                                      // 如果需要长时间运行，应该将其添加到事件循环管理
                                      // LOG_TRACE << "QueueInLoop lambda end";
                                  });
        }
        else
        {
            //std::cerr << "OnHttpRequest cpu : " << conn->request.GetPath() << std::endl;
            // CPU任务，加入CPU队列
            cpu_thread_pool_->AddTask([this, conn]()
                                      {
                                ProcessCpuTask(conn);
                                // 任务完成后，回调到事件循环发送响应
                                sub_loop_.QueueInLoop([this, conn]()
                                                    { SendResponse(conn); 
                                                    }); });
        }
    }

    // 获取文件内容类型
    std::string GetContentType(const std::string &file_path)
    {
        std::string ext = std::filesystem::path(file_path).extension().string();
        if (ext == ".html" || ext == ".htm")
            return "text/html";
        if (ext == ".css")
            return "text/css";
        if (ext == ".js")
            return "application/javascript";
        if (ext == ".png")
            return "image/png";
        if (ext == ".jpg" || ext == ".jpeg")
            return "image/jpeg";
        if (ext == ".gif")
            return "image/gif";
        return "application/octet-stream";
    }

    // 协程函数：处理I/O密集型任务 （静态文件服务）
    Core::Coroutine SubReactor::ProcessIoTask(TcpConnectionPtr conn)
    {
        std::string path = conn->request.GetPath();

        if (path == "/")
        {
            path = "/index.html";
        }

        // 构建完整文件路径
        std::string file_path = root_dir_ + path.substr(1);

        try
        {
            // 检查文件是否存在
            if (!std::filesystem::exists(file_path) || !std::filesystem::is_regular_file(file_path))
            {
                // 文件不存在，返回404
                conn->response.SetStatusCode(Http::StatusCode::NotFound);
                conn->response.SetContentType("text/html");
                conn->response.SetBody("<!DOCTYPE html><html><body><h1>404 Not Found</h1><p>The requested file was not found on this server.</p></body></html>");
            }
            else
            {
                // 打开文件并读取内容
                std::ifstream file(file_path, std::ios::binary);
                if (!file.is_open())
                {
                    // 文件打开失败，返回500
                    conn->response.SetStatusCode(Http::StatusCode::InternalServerError);
                    conn->response.SetContentType("text/html");
                    conn->response.SetBody("<!DOCTYPE html><html><body><h1>500 Internal Server Error</h1><p>Failed to open file.</p></body></html>");
                }
                else
                {
                    size_t file_size = std::filesystem::file_size(file_path);
                    std::string body(file_size, '\0');
                    file.read(body.data(), file_size);

                    // 设置响应
                    conn->response.SetStatusCode(Http::StatusCode::OK);
                    conn->response.SetContentType(GetContentType(file_path));
                    conn->response.SetContentLength(file_size);
                    conn->response.SetBody(body);

                    file.close();
                }
            }
        }
        catch (const std::exception &e)
        {
            // 其他异常，返回500
            conn->response.SetStatusCode(Http::StatusCode::InternalServerError);
            conn->response.SetContentType("text/html");
            conn->response.SetBody("<!DOCTYPE html><html><body><h1>500 Internal Server Error</h1><p>" + std::string(e.what()) + "</p></body></html>");
        }

        // LOG_DEBUG << "ProcessIoTask done";
        // LOG_TRACE << conn->response.ToString();

        sub_loop_.QueueInLoop([this, conn]()
                              { SendResponse(conn); });

        co_return;
    }

    // 处理CPU任务
    void SubReactor::ProcessCpuTask(TcpConnectionPtr conn)
    {
        std::string path = conn->request.GetPath();
        Http::Method method = conn->request.GetMethod();

        std::cerr << "ProcessCpuTask: " << path << " Method: " << (method == Http::Method::POST ? "POST" : method == Http::Method::OPTIONS ? "OPTIONS"
                                                                                                                                           : "OTHER")
                  << std::endl;

        // 处理OPTIONS预检请求
        if (method == Http::Method::OPTIONS && (path == "/login" || path == "/register"))
        {
            std::cerr << "Handling OPTIONS preflight request for: " << path << std::endl;
            SendJsonResponse(conn, 200, "{}");
            return;
        }

        // 检查是否是POST请求到/login或/register
        if (method == Http::Method::POST && (path == "/login" || path == "/register"))
        {
            HandleAuthRequest(conn, path);
        }
        else
        {
            // 其他CPU任务
            conn->response.SetStatusCode(Http::StatusCode::OK);
            conn->response.AddHeader("Content-Type", "text/plain");
            conn->response.SetBody("Hello, World! (CPU Task)");
        }
    }

    // 处理认证请求（登录/注册）
    void SubReactor::HandleAuthRequest(TcpConnectionPtr conn, const std::string &path)
    {
        // cerr << "HandleAuthRequest: Processing " << path << endl;
        try
        {
            // 解析POST请求体（JSON格式）
            std::string body = conn->request.GetBody();
            cerr << "Request body: " << body << endl;

            // 简单的JSON解析（用户名和密码）
            std::string username, password;
            size_t user_pos = body.find("\"username\":\"");
            size_t pass_pos = body.find("\"password\":\"");

            /*
            if (user_pos != std::string::npos && pass_pos != std::string::npos)
            {
                // 改进解析，跳过可能的空格
                user_pos = body.find('"', user_pos);
                if (user_pos != std::string::npos)
                {
                    user_pos++; // 跳过"
                    size_t user_end = body.find('"', user_pos);
                    if (user_end != std::string::npos)
                    {
                        username = body.substr(user_pos, user_end - user_pos);
                    }
                }

                pass_pos = body.find('"', pass_pos);
                if (pass_pos != std::string::npos)
                {
                    pass_pos++; // 跳过"
                    size_t pass_end = body.find('"', pass_pos);
                    if (pass_end != std::string::npos)
                    {
                        password = body.substr(pass_pos, pass_end - pass_pos);
                    }
                }
            }
            */
            if (user_pos != std::string::npos && pass_pos != std::string::npos)
            {
                // 解析用户名
                size_t user_colon_pos = body.find(':', user_pos);
                if (user_colon_pos != std::string::npos)
                {
                    size_t user_quote_start = body.find('"', user_colon_pos);
                    if (user_quote_start != std::string::npos)
                    {
                        size_t user_quote_end = body.find('"', user_quote_start + 1);
                        if (user_quote_end != std::string::npos)
                        {
                            username = body.substr(user_quote_start + 1, user_quote_end - user_quote_start - 1);
                        }
                    }
                }

                // 解析密码
                size_t pass_colon_pos = body.find(':', pass_pos);
                if (pass_colon_pos != std::string::npos)
                {
                    size_t pass_quote_start = body.find('"', pass_colon_pos);
                    if (pass_quote_start != std::string::npos)
                    {
                        size_t pass_quote_end = body.find('"', pass_quote_start + 1);
                        if (pass_quote_end != std::string::npos)
                        {
                            password = body.substr(pass_quote_start + 1, pass_quote_end - pass_quote_start - 1);
                        }
                    }
                }
            }

            cerr << "Parsed username: " << username << ", password: " << password << endl;

            if (username.empty() || password.empty())
            {
                // cerr << "Invalid parameters" << endl;
                SendJsonResponse(conn, 400, "{\"success\": false, \"message\": \"Invalid parameters\"}");
                return;
            }

            // 获取数据库连接池实例
            auto &db_pool = DB::MysqlConnectionPool::GetInstance();
            cerr << "Got database connection pool instance" << endl;

            if (path == "/login")
            {
                cerr << "Calling VerifyLogin" << endl;
                // 处理登录
                bool login_success = db_pool.VerifyLogin(username, password);
                if (login_success)
                {
                    cerr << "Login successful" << endl;
                    SendJsonResponse(conn, 200, "{\"success\": true, \"message\": \"Login successful\"}");
                }
                else
                {
                    cerr << "Login failed" << endl;
                    SendJsonResponse(conn, 401, "{\"success\": false, \"message\": \"Invalid username or password\"}");
                }
            }
            else if (path == "/register")
            {
                cerr << "Calling RegisterUser" << endl;
                // 处理注册
                bool register_success = db_pool.RegisterUser(username, password);
                if (register_success)
                {
                    cerr << "Registration successful" << endl;
                    SendJsonResponse(conn, 200, "{\"success\": true, \"message\": \"Registration successful\"}");
                }
                else
                {
                    cerr << "Registration failed" << endl;
                    SendJsonResponse(conn, 400, "{\"success\": false, \"message\": \"Username already exists\"}");
                }
            }
        }
        catch (const std::exception &e)
        {
            cerr << "Exception in HandleAuthRequest: " << e.what() << endl;
            // 异常处理
            SendJsonResponse(conn, 500, "{\"success\": false, \"message\": \"Internal server error\"}");
        }
    }

    // 发送JSON响应
    void SubReactor::SendJsonResponse(TcpConnectionPtr conn, int status_code, const std::string &json_body)
    {
        conn->response.SetStatusCode(static_cast<Http::StatusCode>(status_code));
        conn->response.AddHeader("Content-Type", "application/json");
        conn->response.AddHeader("Access-Control-Allow-Origin", "*");
        conn->response.AddHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        conn->response.AddHeader("Access-Control-Allow-Headers", "Content-Type, Authorization");
        conn->response.AddHeader("Access-Control-Max-Age", "86400");
        conn->response.SetBody(json_body);

        SendResponse(conn);
    }

    // 判断请求类型
    // 判断请求类型
    bool SubReactor::IsIoTask(const Http::HttpRequest &req)
    {
        std::string path = req.GetPath();
        Http::Method method = req.GetMethod();

        //std::cerr << "IsIoTask: path=" << path << ", method=" << (method == Http::Method::POST ? "POST" : method == Http::Method::OPTIONS ? "OPTIONS"
        //                                                                                                                                  : "GET")
        //          << std::endl;

        // OPTIONS请求到/login或/register需要CPU处理（用于CORS预检）
        if (method == Http::Method::OPTIONS && (path == "/login" || path == "/register"))
        {
            // std::cerr << "IsIoTask: false (OPTIONS to /login or /register)" << std::endl;
            return false;
        }

        // POST请求到/login或/register需要CPU处理
        if (method == Http::Method::POST && (path == "/login" || path == "/register"))
        {
            // std::cerr << "IsIoTask: false (POST to /login or /register)" << std::endl;
            return false;
        }

        // 其他请求作为I/O任务处理
        // std::cerr << "IsIoTask: true (other requests)" << std::endl;
        return true;
    }

    // 发送响应
    void SubReactor::SendResponse(TcpConnectionPtr conn)
    {
        // 检查连接是否已关闭
        if (conn->closed)
        {
            return;
        }

        // 检查是否需要保持长连接
        std::string connection_header = conn->request.GetHeader("Connection");
        bool keep_alive = false;

        if (connection_header.find("keep-alive") != std::string::npos ||
            connection_header.find("Keep-Alive") != std::string::npos)
        {
            keep_alive = true;
            conn->response.AddHeader("Connection", "keep-alive");
            conn->response.AddHeader("Keep-Alive", "timeout=30, max=1000");
        }
        else
        {
            conn->response.AddHeader("Connection", "close");
        }

        std::string response_str = conn->response.ToString();

        // 分块写入，避免大缓冲区
        const char *data = response_str.c_str();
        size_t total_size = response_str.size();
        size_t written = 0;

        while (written < total_size)
        {
            ssize_t nwritten = write(conn->fd, data + written, total_size - written);

            if (nwritten <= 0)
            {
                if (errno == EAGAIN || errno == EWOULDBLOCK)
                {
                    // 非阻塞IO，稍后重试
                    continue;
                }
                else
                {
                    // 写入错误，关闭连接
                    CloseConnection(conn);
                    return;
                }
            }
            written += nwritten;
        }

        if (keep_alive)
        {
            // 保持连接，重置解析器状态
            conn->parser.Reset();
            conn->response.Reset();

            // 重新注册读事件，等待下一个请求
            sub_loop_.UpdateChannel(conn->fd, EventLoop::EventType::kReadEvent,
                                    std::bind(&SubReactor::OnRead, this, conn));
        }
        else
        {
            // 关闭连接
            CloseConnection(conn);
        }
    }

    // 发送错误响应
    void SubReactor::SendErrorResponse(TcpConnectionPtr conn)
    {
        conn->response.SetStatusCode(Http::StatusCode::BadRequest);
        conn->response.AddHeader("Content-Type", "text/plain");
        conn->response.SetBody("Bad Request");

        SendResponse(conn);
    }

    // 关闭连接
    void SubReactor::CloseConnection(TcpConnectionPtr conn)
    {
        if (conn->closed)
        {
            return;
        }
        conn->closed = true;

        // 先移除事件监听
        sub_loop_.RemoveChannel(conn->fd);

        // 然后关闭文件描述符
        if (conn->fd >= 0)
        {
            close(conn->fd);
            conn->fd = -1; // 标记为已关闭
        }

        // 最后从连接表中移除
        connections_.erase(conn->fd);
        connection_count_.fetch_sub(1, std::memory_order_release);
    }
}