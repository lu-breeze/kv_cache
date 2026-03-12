#include "EventLoop.h"
#include "TcpServer.h"
#include "KVCache.h"
#include "RespParser.h"
#include "threadpool.h"
#include <iostream>
#include <algorithm>
#include <signal.h>
#include <string_view>

// 辅助函数构建 RESP 响应
std::string build_simple_string(std::string_view s)
{
    return "+" + std::string(s) + "\r\n";
}

std::string build_error(std::string_view s)
{
    return "-ERR " + std::string(s) + "\r\n";
}

std::string build_integer(long long n)
{
    return ":" + std::to_string(n) + "\r\n";
}

std::string build_bulk_string(std::string_view s)
{
    return "$" + std::to_string(s.length()) + "\r\n" + std::string(s) + "\r\n";
}

std::string build_null_bulk()
{
    return "$-1\r\n";
}

// 业务逻辑核心
void process_command_task(const TcpConnection::Ptr &conn, const std::vector<std::string> &args, KVCache &cache)
{
    if (args.empty())
    {
        conn->send(build_error("Invalid command format"));
        return;
    }

    std::string cmd_name = args[0];
    std::transform(cmd_name.begin(), cmd_name.end(), cmd_name.begin(), ::toupper);

    try
    {
        if (cmd_name == "SET" && args.size() == 3)
        {
            const std::string &key = args[1];
            const std::string &val = args[2];
            cache.set(key, val);
            conn->send(build_simple_string("OK"));
        }
        else if (cmd_name == "GET" && args.size() == 2)
        {
            const std::string &key = args[1];
            auto val = cache.get(key);
            if (val)
            {
                conn->send(build_bulk_string(*val));
            }
            else
            {
                conn->send(build_null_bulk());
            }
        }
        else if (cmd_name == "DEL" && args.size() == 2)
        {
            const std::string &key = args[1];
            int count = cache.del(key);
            conn->send(build_integer(count));
        }
        else if (cmd_name == "INCR" && args.size() == 2)
        {
            const std::string &key = args[1];
            long long newVal = cache.incr(key);
            conn->send(build_integer(newVal));
        }
        else if (cmd_name == "INCRBY" && args.size() == 3)
        {
            const std::string &key = args[1];
            try
            {
                long long increment = std::stoll(args[2]);
                long long newVal = cache.incrBy(key, increment);
                conn->send(build_integer(newVal));
            }
            catch (...)
            {
                conn->send(build_error("value is not an integer or out of range"));
            }
        }
        else if (cmd_name == "PING")
        {
            conn->send(build_simple_string("PONG"));
        }
        else
        {
            conn->send(build_error("Unknown command or wrong number of arguments for '" + cmd_name + "'"));
        }
    }
    catch (const std::exception &e)
    {
        conn->send(build_error(std::string("Internal error: ") + e.what()));
    }
}

int main()
{
    // 忽略 SIGPIPE，防止写入断开连接时导致进程退出
    signal(SIGPIPE, SIG_IGN);

    ThreadPool pool;
    pool.setMode(PoolMode::MODE_FIXED);
    pool.start(8);

    int port = 6380;
    EventLoop loop;
    TcpServer server(&loop, port);

    // 初始化业务数据存储
    KVCache cache;

    server.setConnectionCallback([](const TcpConnection::Ptr &conn)
                                 {
        if (conn) { // 连接建立
            std::cout << "Client connected: " << conn->id() << std::endl;
        } });

    // 消息处理回调，Zero-Copy 解析核心
    server.setMessageCallback([&cache, &pool](const TcpConnection::Ptr &conn, std::string &buffer)
                              {
        RespParser parser;
        
        std::string_view view = buffer; // 创建视图
        size_t totalConsumed = 0;

        while (true) {
            // 尝试解析当前视图
            auto result = parser.parse(view);

            if (result.has_value()) {
                // 解析成功一条命令
                size_t bytesProcessed = result->consumed;
                
                // 执行业务逻辑
                RespValue& cmd = result->value;
                if (cmd.type == RespValue::Type::ARRAY) {
                    std::vector<std::string> args;
                    args.reserve(cmd.array.size());
                    for (auto& item : cmd.array) {
                        args.emplace_back(item.bulk_str);
                    }
                    pool.submitTask([conn, args = std::move(args), &cache]() {
                        process_command_task(conn, args, cache);
                    });
                }

                // 移动游标
                totalConsumed += bytesProcessed;
                view.remove_prefix(bytesProcessed); // string_view 自身向后缩进
                
                // 如果 buffer 没数据了，跳出
                if (view.empty()) break;
            } else {
                // 数据不够完整，停止解析，等待下次 read
                break;
            }
        }

        // 从 buffer 中移除已处理的数据，只有这里发生一次内存移动 ，之前全是 string_view 操作
        if (totalConsumed > 0) {
            buffer.erase(0, totalConsumed);
        } });

    // 启动服务器
    server.start();

    // 进入事件循环
    loop.loop();

    return 0;
}

//redis-benchmark -p 6380 -c 50 -n 100000 -t set,get,incr
//(printf '*3\r\n$3\r\nSET\r\n$1\r\nx\r\n$1\r\n1\r\n*2\r\n$3\r\nGET\r\n$1\r\nx\r\n') | nc localhost 6380
//(printf '*3\r\n$3\r\nSET\r\n$1\r\na\r\n'; sleep 1; printf '$1\r\nb\r\n') | nc localhost 6380
