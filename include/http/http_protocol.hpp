#pragma once

#include <string>
#include <unordered_map>

namespace Http
{
    // HTTP方法
    enum class Method
    {
        GET,
        POST,
        PUT,
        DELETE,
        HEAD,
        OPTIONS,
        PATCH,
        TRACE,
        CONNECT,
        UNKNOWN
    };

    // HTTP状态码
    enum class StatusCode
    {
        OK = 200,
        Created = 201,
        Accepted = 202,
        NoContent = 204,
        BadRequest = 400,
        Unauthorized = 401,
        Forbidden = 403,
        NotFound = 404,
        MethodNotAllowed = 405,
        InternalServerError = 500,
        NotImplemented = 501,
        BadGateway = 502,
        ServiceUnavailable = 503
    };

    // HTTP版本
    enum class Version
    {
        HTTP_1_0,
        HTTP_1_1,
        HTTP_2_0,
        UNKNOWN
    };

    // 常用的MIME类型
    extern const std::unordered_map<std::string, std::string> kMimeTypes;

    // 状态码到状态描述的映射
    extern const std::unordered_map<StatusCode, std::string> kStatusMessages;

    // 方法字符串到枚举的映射
    extern const std::unordered_map<std::string, Method> kMethodMap;

    // 版本字符串到枚举的映射
    extern const std::unordered_map<std::string, Version> kVersionMap;
}
