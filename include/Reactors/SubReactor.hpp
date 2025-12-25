#pragma once
#include <memory>
#include <unordered_map>
#include <queue>
#include <mutex>
#include <atomic>
#include <vector>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <iostream>

#include <fstream>  
#include <filesystem>

#include <thread>
#include "coroutine/Coroutine.hpp"
#include "thread/thread_pool.hpp"
#include "Reactors/event_loop.hpp"
// #include "concurrentqueue.hpp"
// http
#include "http/http_request.hpp"
#include "http/http_response.hpp"
#include "http/http_parser.hpp"

namespace Reactors
{
    struct IoTask
    {
        std::function<void()> task;
        int fd; // 关联的文件描述符
    };

    struct CpuTask
    {
        std::function<void()> task;
        std::function<void()> callback; // 任务完成后的回调
    };

    struct TcpConnection;

    using TcpConnectionPtr = std::shared_ptr<struct TcpConnection>;

    struct TcpConnection
    {
        int fd;
        sockaddr_in client_addr;
        Http::HttpRequest request;
        Http::HttpResponse response;
        Http::HttpParser parser;
        bool closed = false; // 连接是否已关闭
        std::string read_buffer;

        TcpConnection(int fd_, const sockaddr_in &addr_)
            : fd(fd_), client_addr(addr_), request(), response(), parser() {}
    };

    class SubReactor
    {
    private:
        EventLoop sub_loop_;
        // std::atomic<bool> stop_{false};

        // io
        // Core::CoroutineList coroutines_;
        // cpu
        std::shared_ptr<WorkStealingPool> cpu_thread_pool_;

        // 无锁队列
        // moodycamel::ConcurrentQueue<IoTask> io_task_queue_;
        // moodycamel::ConcurrentQueue<CpuTask> cpu_task_queue_;

        // 待处理连接队列
        std::queue<std::pair<int, sockaddr_in>> pending_fds_;
        std::mutex queue_mutex_;

        std::unordered_map<int, TcpConnectionPtr> connections_;
        std::atomic<size_t> connection_count_{0};

        // 静态文件根目录
        std::string root_dir_;

    public:
        SubReactor(const std::string &root_dir = "./root/");

        ~SubReactor();

        // 启动子Reactor的事件循环
        void Start();

        // 停止子Reactor的事件循环
        void Stop();

        size_t GetConnectionCount() const;

        void AddConnection(int client_fd, const sockaddr_in &addr);

        void HandlePendingConnections();
    private:
        // 为新连接创建处理逻辑
        void CreateConnection(int fd, const sockaddr_in &addr);

        // 读事件处理
        void OnRead(TcpConnectionPtr conn);

        // http请求处理
        void OnHttpRequest(TcpConnectionPtr conn);

        // 处理认证请求（登录/注册）
        void HandleAuthRequest(TcpConnectionPtr conn, const std::string &path);

        // 发送JSON响应
        void SendJsonResponse(TcpConnectionPtr conn, int status_code, const std::string &json_body);

        // 判断请求类型
        bool IsIoTask(const Http::HttpRequest &req);

        // 处理IO任务
        Core::Coroutine ProcessIoTask(TcpConnectionPtr conn);

        // 处理CPU任务
        void ProcessCpuTask(TcpConnectionPtr conn);

        // 发送响应
        void SendResponse(TcpConnectionPtr conn);

        // 发送错误响应
        void SendErrorResponse(TcpConnectionPtr conn);
    
        // 关闭连接
        void CloseConnection(TcpConnectionPtr conn);
    
    };
}









#if 0
namespace Reactors
{
    class SubReactor
    {
        enum class TaskType
        {
            CPU,
            IO
        };

    private:
        EventLoop sub_loop_;

        // cpu
        // std::vector<std::shared_ptr<Core::Coroutine>> coroutines_;
        Core::CoroutineCoroutineList coroutines_;
        // io
        // std::vector<std::shared_ptr<std::thread>> io_threads_;
        WorkStealingPool io_pool_;

        // 无锁队列
        moodycamel::ConcurrentQueue<IoTask> io_task_queue_;
        moodycamel::ConcurrentQueue<CpuTask> cpu_task_queue_;

    
    public:
        SubReactor()
        {
            // 不需要在这里注册唤醒事件处理函数，因为EventLoop已经处理了
            // 待处理连接会通过AddConnection方法触发事件循环处理
        }

        // 启动子Reactor的事件循环
        void Start()
        {
            sub_loop_.Run();
        }

        // 停止子Reactor的事件循环
        void Stop()
        {
            sub_loop_.Stop();
        }

        // 获取当前连接数
        size_t GetConnectionCount() const
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            return coroutines_.size() + io_task_queue_.size() + cpu_task_queue_.size();
        }

        void AddConnection(int client_fd, const sockaddr_in &addr)
        {
            {
                std::lock_guard<std::mutex> lock(queue_mutex_);
                pending_fds_.emplace(client_fd, addr);
            }
            // 使用QueueInLoop将处理任务添加到事件循环中
            sub_loop_.QueueInLoop([this]()
                                  { HandlePendingConnections(); });
        }

        // 处理待处理的连接
        void HandlePendingConnections()
        {
            std::queue<std::pair<int, sockaddr_in>> temp_queue;
            {
                std::lock_guard<std::mutex> lock(queue_mutex_);
                temp_queue.swap(pending_fds_);
            }

            while (!temp_queue.empty())
            {
                auto [fd, addr] = temp_queue.front();
                temp_queue.pop();
                CreateCoroutineForConnection(fd, addr);
            }
        }

    private:
        // 为新连接创建协程
        void CreateCoroutineForConnection(int fd, const sockaddr_in &addr)
        {
            // 这里实现协程的创建和处理逻辑
            // 示例：创建一个处理连接的协程
            auto coroutine = std::make_shared<Core::Coroutine>(HandleConnection(fd, addr));
            coroutines_.push_back(coroutine);
            sub_loop_.AddCoroutine(coroutine);
        }

        // 连接处理协程函数
        Core::Coroutine HandleConnection(int fd, const sockaddr_in &addr)
        {
            // 这里实现具体的连接处理逻辑
            // 示例：简单的回显服务
            char buffer[1024];
            ssize_t nread;

            while ((nread = read(fd, buffer, sizeof(buffer))) > 0)
            {
                write(fd, buffer, nread);
                co_yield;
            }

            close(fd);
            co_return;
        }
    };
} // namespace Reactors

#endif