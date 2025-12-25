#include "http/http_request.hpp"
#include <algorithm>
#include <sstream>

using namespace Http;

bool HttpRequest::ParseRequestLine(const std::string& line) {
    std::istringstream iss(line);
    std::string method_str, version_str;
    
    if (!(iss >> method_str >> url_ >> version_str)) {
        return false;
    }
    
    // 解析方法
    if (method_str == "GET") {
        method_ = Method::GET;
    } else if (method_str == "POST") {
        method_ = Method::POST;
    } else if (method_str == "PUT") {
        method_ = Method::PUT;
    } else if (method_str == "DELETE") {
        method_ = Method::DELETE;
    } else {
        method_ = Method::UNKNOWN;
    }
    
    // 解析版本
    if (version_str == "HTTP/1.0") {
        version_ = Version::HTTP_1_0;
    } else if (version_str == "HTTP/1.1") {
        version_ = Version::HTTP_1_1;
    } else {
        version_ = Version::UNKNOWN;
    }
    
    // 解析URL
    if (!ParseUrl(url_)) {
        return false;
    }
    
    // 确定任务类型
    DetermineTaskType();
    
    return true;
}

bool HttpRequest::ParseHeaderLine(const std::string& line) {
    auto colon_pos = line.find(':');
    if (colon_pos == std::string::npos) {
        return false;
    }
    
    std::string key = line.substr(0, colon_pos);
    std::string value = line.substr(colon_pos + 1);
    
    // 修剪空格
    key.erase(0, key.find_first_not_of(" \t"));
    key.erase(key.find_last_not_of(" \t") + 1);
    value.erase(0, value.find_first_not_of(" \t"));
    value.erase(value.find_last_not_of(" \t") + 1);
    
    // 转换key为小写
    std::transform(key.begin(), key.end(), key.begin(), ::tolower);
    
    headers_[key] = value;
    
    // 检查Content-Length
    if (key == "content-length") {
        try {
            content_length_ = std::stoul(value);
        } catch (...) {
            content_length_ = 0;
        }
    }
    
    return true;
}

std::string HttpRequest::GetHeader(const std::string& key) const {
    std::string lower_key = key;
    std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);
    
    auto it = headers_.find(lower_key);
    if (it != headers_.end()) {
        return it->second;
    }
    return "";
}

bool HttpRequest::ParseUrl(const std::string& url) {
    // 简单的URL解析，只处理path和query
    auto query_pos = url.find('?');
    if (query_pos != std::string::npos) {
        path_ = url.substr(0, query_pos);
        query_ = url.substr(query_pos + 1);
    } else {
        path_ = url;
        query_.clear();
    }
    
    // 确保path以/开头
    if (path_.empty() || path_[0] != '/') {
        path_ = "/" + path_;
    }
    
    return true;
}

void HttpRequest::DetermineTaskType() {
    // 基于方法和URL确定任务类型
    if (method_ == Method::GET || method_ == Method::HEAD) {
        // GET请求通常是IO密集型（读取文件）
        task_type_ = TaskType::IO;
    } else {
        // POST/PUT/DELETE等请求可能涉及更多CPU处理
        task_type_ = TaskType::CPU;
    }
    
    // 特殊URL路径处理
    if (path_.find("/api/compute") != std::string::npos) {
        // 计算类API，标记为CPU密集型
        task_type_ = TaskType::CPU;
    } else if (path_.find("/api/file") != std::string::npos) {
        // 文件操作API，标记为IO密集型
        task_type_ = TaskType::IO;
    }
}