#include "http/http_parser.hpp"
#include <sstream>
#include <algorithm>
#include <cctype>

namespace Http
{
    bool HttpParser::Parse(const char *data, size_t len, HttpRequest &request)
    {
        if (len == 0)
            return false;

        const char *start = data;
        const char *end = data + len;

        while (start < end && state_ != ParseState::COMPLETE && state_ != ParseState::ERROR && state_ != ParseState::BODY)
        {
            // 查找行结束符
            const char *line_end = nullptr;
            for (const char *p = start; p < end - 1; ++p)
            {
                if (p[0] == '\r' && p[1] == '\n')
                {
                    line_end = p;
                    break;
                }
            }

            if (line_end != nullptr)
            {
                // 找到行结束符
                current_line_.append(start, line_end - start);
                size_t consumed = (line_end - start) + 2; // 包括\r\n
                start = line_end + 2; // 跳过\r\n

                switch (state_)
                {
                case ParseState::REQUEST_LINE:
                    if (!ParseRequestLine(request))
                    {
                        state_ = ParseState::ERROR;
                        return false;
                    }
                    state_ = ParseState::HEADERS;
                    parsed_bytes_ += consumed;
                    current_line_.clear();
                    break;

                case ParseState::HEADERS:
                    if (current_line_.empty())
                    {
                        // 空行表示头部结束
                        state_ = ParseState::BODY;
                        parsed_bytes_ += consumed;
                        current_line_.clear();

                        // 对于GET请求，如果没有Content-Length，立即标记为完成
                        content_length_ = request.GetContentLength();
                        if (content_length_ == 0)
                        {
                            state_ = ParseState::COMPLETE;
                            request.SetComplete(true);
                        }
                    }
                    else
                    {
                        if (!ParseHeaders(request))
                        {
                            state_ = ParseState::ERROR;
                            return false;
                        }
                        parsed_bytes_ += consumed;
                        current_line_.clear();
                    }
                    break;

                case ParseState::BODY:
                    // 在BODY状态下，我们不应该按行解析
                    break;

                default:
                    break;
                }
            }
            else
            {
                // 没有找到行结束符，累积数据到current_line_，但不增加parsed_bytes_
                current_line_.append(start, end - start);
                // 不增加parsed_bytes_，因为数据还没有被处理
                start = end;
            }
        }

        // 处理BODY状态
        if (state_ == ParseState::BODY)
        {
            content_length_ = request.GetContentLength();
            if (content_length_ == 0)
            {
                state_ = ParseState::COMPLETE;
                request.SetComplete(true);
            }
            else
            {
                // start指针应该指向请求体数据的开始位置
                const char *body_start = data + parsed_bytes_;

                // 计算剩余需要读取的字节数
                size_t remaining = content_length_ - body_parsed_;
                // 计算当前可以读取的字节数（不超过剩余字节数和当前数据长度）
                size_t to_read = std::min(remaining, static_cast<size_t>(end - body_start));

                if (to_read > 0)
                {
                    // 将当前数据追加到请求体
                    std::string body_part(body_start, to_read);
                    // 注意：如果请求体很大，这里应该使用追加而不是替换
                    if (body_parsed_ == 0)
                    {
                        request.SetBody(body_part);
                    }
                    else
                    {
                        // 获取当前请求体并追加
                        std::string current_body = request.GetBody();
                        current_body.append(body_part);
                        request.SetBody(current_body);
                    }
                    body_parsed_ += to_read;
                    parsed_bytes_ += to_read;
                }

                if (body_parsed_ >= content_length_)
                {
                    state_ = ParseState::COMPLETE;
                    request.SetComplete(true);
                }
            }
        }

        return state_ != ParseState::ERROR;
    }

    void HttpParser::Reset()
    {
        state_ = ParseState::REQUEST_LINE;
        current_line_.clear();
        content_length_ = 0;
        parsed_bytes_ = 0;
        body_parsed_ = 0;
    }

    bool HttpParser::ParseRequestLine(HttpRequest& request)
    {
        std::istringstream ss(current_line_);
        std::string method_str, url, version_str;

        if (!(ss >> method_str >> url >> version_str))
        {
            return false;
        }

        return request.ParseRequestLine(current_line_);
    }

    bool HttpParser::ParseHeaders(HttpRequest& request)
    {
        return request.ParseHeaderLine(current_line_);
    }

    bool HttpParser::ParseBody(HttpRequest& request)
    {
        // 这里的逻辑在Parse函数中已经处理
        return true;
    }

    bool HttpParser::FindLineEnd(const char* data, size_t len)
    {
        for (size_t i = 0; i < len - 1; ++i)
        {
            if (data[i] == '\r' && data[i + 1] == '\n')
            {
                return true;
            }
        }
        return false;
    }
}