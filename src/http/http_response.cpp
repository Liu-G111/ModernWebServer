#include "http/http_response.hpp"
#include <sstream>
#include <algorithm>
#include <chrono>
#include <iomanip>

using namespace Http;

std::string HttpResponse::BuildResponse() const {
    std::ostringstream oss;
    
    // 状态行
    oss << GetVersionString() << " " << static_cast<int>(GetStatusCode()) << " " << GetStatusMessage() << "\r\n";
    
    // 头部
    for (const auto& [key, value] : headers_) {
        oss << key << ": " << value << "\r\n";
    }
    
    // 空行
    oss << "\r\n";
    
    // 响应体
    oss << body_;
    
    return oss.str();
}

std::string HttpResponse::GetVersionString() const {
    switch (version_) {
        case Version::HTTP_1_0:
            return "HTTP/1.0";
        case Version::HTTP_1_1:
            return "HTTP/1.1";
        default:
            return "HTTP/1.1";
    }
}

std::string HttpResponse::GetStatusMessage() const {
    switch (status_code_) {
        case StatusCode::OK:
            return "OK";
        case StatusCode::BadRequest:
            return "Bad Request";
        case StatusCode::NotFound:
            return "Not Found";
        case StatusCode::InternalServerError:
            return "Internal Server Error";
        default:
            return "Internal Server Error";
    }
}