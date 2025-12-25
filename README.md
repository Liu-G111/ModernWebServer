# ModernWebServer

一个基于C++20的高性能现代Web服务器，采用多Reactor架构和协程技术，支持高并发连接处理。

## 🚀 主要特性

- **多Reactor架构**：主Reactor负责连接接受，子Reactor负责I/O事件处理
- **C++20协程支持**：高效的异步I/O处理，减少线程上下文切换
- **智能路径检测**：自动检测项目根目录，确保静态文件服务稳定性
- **MySQL连接池**：单例模式，支持登录验证和用户注册
- **异步日志系统**：高性能日志记录，支持多级别日志输出
- **HTTP协议支持**：完整的HTTP请求解析和响应构建
- **连接复用**：支持Keep-Alive连接，提高连接效率
- **性能优化**：经过wrk压力测试，支持高并发场景

## 📊 性能指标

- **QPS**: 40,000+ (20线程1000连接)
- **平均延迟**: 40ms (高并发场景)
- **支持连接数**: 5000+ 并发连接
- **内存使用**: 高效的内存管理

## 🏗️ 项目结构
ModernWebServer/ 
├── include/ # 头文件 
│ ├── Reactors/ # Reactor架构组件 
│ │ ├── MainReactor.hpp 
│ │ ├── SubReactor.hpp 
│ │ ├── ReactorManager.hpp 
│ │ ├── LoadBalancer.hpp 
│ │ └── event_loop.hpp 
│ ├── http/ # HTTP协议实现 
│ │ ├── http_parser.hpp 
│ │ ├── http_request.hpp 
│ │ ├── http_response.hpp 
│ │ └── http_protocol.hpp 
│ ├── log/ # 日志系统 
│ │ ├── Logger.hpp 
│ │ ├── AsynLogging.hpp 
│ │ └── ... 
│ ├── db/ # 数据库组件 
│ │ └── mysql_connectionPool.hpp 
│ ├── coroutine/ # 协程库 
│ │ ├── Coroutine.hpp 
│ │ └── CoroutineList.hpp 
│ ├── thread/ # 线程池 
│ │ └── thread_pool.hpp 
│ ├── config.hpp # 配置管理 
│ └── server.hpp # 服务器封装类 
├── src/ # 源文件实现 
│ ├── Reactors/ 
│ ├── http/ 
│ ├── log/ 
│ └── db/ 
├── example/ # 示例代码 
│ ├── Server.cpp # 服务器使用示例 
│ ├── testReactors.cpp # Reactor测试 
│ ├── testMysqlPool.cpp # 数据库连接池测试 
│ └── testlog.cpp # 日志系统测试 
├── root/ # 静态文件根目录 
│ ├── index.html 
│ └── about.html 
├── build/ # 构建目录 
└── bin/ # 可执行文件输出目录


## 🛠️ 快速开始

### 环境要求

- **C++20兼容编译器** (GCC 11+ 或 Clang 14+)
- **CMake 3.16+**
- **MySQL 8.0+**
- **Linux环境** (推荐Ubuntu 20.04+)

### 编译项目

```bash
# 克隆项目
git clone <repository-url>
cd ModernWebServer

# 创建构建目录
mkdir build && cd build

# 配置和编译
cmake ..
make -j$(nproc)

# 编译示例程序
make -j$(nproc) example
```

### 运行服务器

**方式一：使用封装类（推荐）**
```bash
cd build/example
./Server -p 8080 -t 8
```

**方式二：直接运行Reactor测试**
```bash
cd build/example
./testReactors
```

**命令行参数**：
```bash
-p <port>           服务器端口 (默认: 7070)
-r <root_dir>       根目录路径 (默认: 自动检测)
-t <threads>        子Reactor数量 (默认: CPU核心数)
-h <host>           数据库主机 (默认: localhost)
-u <user>           数据库用户 (默认: root)
-P <password>       数据库密码 (默认: 111111)
-d <database>       数据库名 (默认: testdb)
-m <port>           数据库端口 (默认: 3306)
-n <max_conn>       最大数据库连接数 (默认: 50)
-l <min_conn>       最小数据库连接数 (默认: 5)
-s <file_size>      日志文件大小 (默认: 1MB)
-c <file_count>     日志文件数量 (默认: 3)
```

## 📡 API接口

### 静态文件服务
- **路径**: `/` (自动重定向到index.html)
- **支持文件类型**: HTML, CSS, JS, 图片等

### 用户认证接口

**用户登录**
```http
POST /login
Content-Type: application/json

{
    "username": "testuser",
    "password": "testpassword"
}
```

**响应**:
```json
{
    "success": true,
    "message": "Login successful"
}
```

**用户注册**
```http
POST /register
Content-Type: application/json

{
    "username": "newuser",
    "password": "newpassword"
}
```

**响应**:
```json
{
    "success": true,
    "message": "Registration successful"
}
```

## 🗄️ 数据库配置

### 创建数据库和表

```sql
CREATE DATABASE testdb;
USE testdb;

CREATE TABLE users (
    id INT AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(50) UNIQUE NOT NULL,
    password VARCHAR(64) NOT NULL COMMENT 'SHA256加密密码',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);
```

### 测试数据库连接

```bash
cd build/example
./testMysqlPool
```

## 🧪 性能测试

### 使用wrk进行压力测试

```bash
# 基本测试 (20线程, 1000连接, 30秒)
wrk -t20 -c1000 -d30s --latency http://localhost:7070/

# 高并发测试 (20线程, 5000连接)
wrk -t20 -c5000 -d30s --latency http://localhost:7070/

# 带Keep-Alive测试
wrk -t20 -c1000 -d30s --latency -H "Connection: keep-alive" http://localhost:7070/
```
<img width="1185" height="418" alt="屏幕截图 2025-12-25 194429" src="https://github.com/user-attachments/assets/280e9db8-db91-42a6-a01e-7273b3e60df5" />


### 测试日志

```bash
cd build/example
./testlog
```

## 🔧 配置说明

服务器支持多种配置方式：

### 1. 命令行参数
```bash
./Server -p 8080 -t 4 -r /path/to/root
```

### 2. 代码配置
```cpp
#include "server.hpp"

ModernWebServer server;
server.Initialize(argc, argv);  // 使用命令行参数
// 或
// server.Initialize();          // 使用默认配置
server.Start();
```

### 3. 自动路径检测
服务器会自动检测项目根目录，确保静态文件服务的正确性。

## 🐛 故障排除

### 常见问题

**1. 端口被占用**
```bash
# 检查端口占用
netstat -tulpn | grep 7070
# 或使用其他端口
./Server -p 8080
```

**2. 数据库连接失败**
- 确保MySQL服务正在运行
- 检查数据库连接参数是否正确
- 验证数据库用户权限

**3. 权限问题**
```bash
# 确保有足够的权限
sudo setcap 'cap_net_bind_service=+ep' ./Server
```

**4. 静态文件404错误**
- 检查root目录是否存在
- 验证文件路径权限
- 查看服务器日志获取详细信息

## 📈 性能优化建议

1. **调整线程数**: 根据CPU核心数设置合适的子Reactor数量
2. **优化日志级别**: 生产环境建议使用INFO级别减少日志开销
3. **数据库优化**: 合理设置连接池大小，使用索引优化查询
4. **静态文件缓存**: 考虑添加ETag和Cache-Control头

## 🤝 贡献指南

欢迎提交Issue和Pull Request来改进项目！

## 📄 许可证

Apache License 2.0

## 📞 联系方式

如有问题或建议，请通过以下方式联系：
- 提交GitHub Issue
- 发送邮件至项目维护者

---

**注意**: 本项目仍在积极开发中，API和配置可能会发生变化。建议在生产环境中进行充分测试。
