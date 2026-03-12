# 🚀 kv_cache

基于 C++17 编写的高性能、轻量级内存键值（KV）数据库。本项目从零实现了类似于 Redis 的核心功能，采用经典的 **Reactor 事件驱动架构**，并结合**分片并发缓存**与**自定义任务线程池**，旨在提供高吞吐、低延迟的非阻塞网络数据读写服务。

## ✨ 核心特性

* **🚀 Reactor 网络模型**: 底层封装 `epoll` 实现 I/O 多路复用，通过 `EventLoop`、`Channel` 和 `EpollPoller` 实现高效的非阻塞事件分发与回调。
* **⚡ 零拷贝 RESP 解析**: 完全遵循标准 Redis 序列化协议 (RESP)。通过 C++17 的 `std::string_view` 实现零拷贝（Zero-Copy）解析，极大减少了内存分配与拷贝开销。
* **🛡️ 线程安全的分片缓存**: 摒弃全局大锁，设计了 `KVCacheShard` 分片机制（默认 16 分片）。每个分片独立使用 `std::shared_mutex` (读写锁) 保护底层 `std::unordered_map`，极大降低了高并发场景下的锁冲突。
* **⚙️ 健壮的自定义线程池**: 实现了带有优先级的任务队列，支持 `Fixed` (固定) 和 `Cached` (动态扩展) 两种运行模式，并提供三种灵活的任务拒绝策略 (`Abort`, `Discard`, `CallerRuns`)，确保网络 I/O 线程与业务逻辑处理彻底解耦。
* **🔌 优雅连接管理**: 完善的 TCP 连接生命周期管理，处理了非阻塞 I/O 的读写积压、对端异常断开及 SIGPIPE 信号等边缘情况。

## 🛠️ 支持的命令

目前项目支持以下标准 Redis 命令，可以直接使用 `redis-cli` 或 `redis-benchmark` 进行交互测试：

| 命令 | 说明 | 示例 |
| :--- | :--- | :--- |
| **SET** | 存储键值对 | `SET key value` |
| **GET** | 获取对应键的值 | `GET key` |
| **DEL** | 删除指定键 | `DEL key` |
| **INCR** | 将键存储的数字值加 1 | `INCR counter` |
| **INCRBY**| 将键存储的数字值加上指定增量 | `INCRBY counter 10` |
| **PING** | 测试连接状态 | `PING` |

## 🏗️ 架构概览

请求处理的生命周期：
1. **网络接入**: `EpollPoller` 监听到客户端的可读事件，交由 `TcpConnection` 读取数据到 `inputBuffer_`。
2. **协议解析**: `RespParser` 运用 `std::string_view` 从 Buffer 中解析出完整的 RESP 命令。
3. **任务分派**: 解析完成的命令被打包为 `Task`，提交至 `ThreadPool` 中异步执行，主线程迅速返回继续监听 epoll。
4. **业务执行**: 线程池工作线程接手任务，对 `KVCache` 进行定位分片、加锁、读写数据。
5. **响应返回**: 组装 RESP 格式响应，通过线程安全的 `send` 接口写入 `outputBuffer_`，由底层的 EPOLLOUT 事件触发真实的数据发送。

## 💻 编译与运行

**环境要求：**
* Linux 操作系统
* G++ (支持 C++17 或更高版本)

**编译项目：**
*(假设当前目录下包含所有源码文件)*
```bash
g++ -std=c++17 -pthread -O2 *.cpp -o kv_cache