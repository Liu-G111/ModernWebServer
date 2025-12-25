#pragma once

#include <string>
#include <unordered_map>
#include "http_protocol.hpp"

namespace Http
{
    // 任务类型枚举
    enum class TaskType
    {
        IO, // I/O密集型任务
        CPU // CPU密集型任务
    };

    // HTTP请求类
    class HttpRequest
    {
    public:
        HttpRequest() : method_(Method::UNKNOWN), version_(Version::UNKNOWN), content_length_(0), task_type_(TaskType::IO) {}

        // 解析请求行
        bool ParseRequestLine(const std::string &line);

        // 解析请求头部
        bool ParseHeaderLine(const std::string &line);

        // 设置请求体
        void SetBody(const std::string &body) { body_ = body; }

        // 获取方法
        Method GetMethod() const { return method_; }

        // 获取URL
        const std::string &GetUrl() const { return url_; }

        // 获取URL路径部分
        const std::string &GetPath() const { return path_; }

        // 获取版本
        Version GetVersion() const { return version_; }

        // 获取头部字段
        const std::unordered_map<std::string, std::string> &GetHeaders() const { return headers_; }

        // 获取特定头部字段
        std::string GetHeader(const std::string &key) const;

        // 获取请求体
        const std::string &GetBody() const { return body_; }

        // 获取内容长度
        size_t GetContentLength() const { return content_length_; }

        // 检查是否是完整的请求
        bool IsComplete() const { return complete_; }

        // 设置请求为完整
        void SetComplete(bool complete = true) { complete_ = complete; }

        // 获取任务类型
        TaskType GetTaskType() const { return task_type_; }

        // 设置任务类型
        void SetTaskType(TaskType type) { task_type_ = type; }

    private:
        // 解析URL
        bool ParseUrl(const std::string &url);

        // 根据URL和方法判断任务类型
        void DetermineTaskType();

    private:
        Method method_;                                        // 请求方法
        std::string url_;                                      // 请求URL
        std::string path_;                                     // URL路径部分
        std::string query_;                                    // URL查询部分
        Version version_;                                      // HTTP版本
        std::unordered_map<std::string, std::string> headers_; // 请求头部
        std::string body_;                                     // 请求体
        size_t content_length_;                                // 内容长度
        bool complete_;                                        // 请求是否完整
        TaskType task_type_;                                   // 任务类型（IO或CPU）
    };
}
