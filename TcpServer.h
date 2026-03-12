#pragma once
#include "EventLoop.h"
#include "TcpConnection.h"
#include "Channel.h" 
#include <unordered_map>
#include <vector>
#include <memory>

class TcpServer {
public:
    using ConnectionCallback = std::function<void(const TcpConnection::Ptr&)>;
    using MessageCallback = std::function<void(const TcpConnection::Ptr&, std::string&)>;

    TcpServer(EventLoop* loop, int port);
    ~TcpServer();

    void start();

    void setConnectionCallback(ConnectionCallback cb) { connectionCallback_ = std::move(cb); }
    void setMessageCallback(MessageCallback cb) { messageCallback_ = std::move(cb); }

private:
    void newConnection(int sockfd);
    void removeConnection(const TcpConnection::Ptr& conn);

    EventLoop* loop_;
    int port_;
    int listenFd_;
    std::unique_ptr<Channel> acceptorChannel_; 
    int nextConnId_;

    std::unordered_map<std::string, TcpConnection::Ptr> connections_; 

    ConnectionCallback connectionCallback_;
    MessageCallback messageCallback_;
};