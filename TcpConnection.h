#pragma once
#include "EventLoop.h"
#include "Channel.h"
#include <memory>
#include <string>
#include <functional>
#include <iostream>
#include <unistd.h>
#include <mutex>

class TcpConnection : public std::enable_shared_from_this<TcpConnection> {
public:
    using Ptr = std::shared_ptr<TcpConnection>;
    using ConnectionCallback = std::function<void(const Ptr&)>;
    using MessageCallback = std::function<void(const Ptr&, std::string&)>;
    using CloseCallback = std::function<void(const Ptr&)>;

    TcpConnection(EventLoop* loop, int fd, int id);
    ~TcpConnection();

    // 给用户调用的接口
    void send(const std::string& message);
    void shutdown(); 
    
    // 绑定回调
    void setConnectionCallback(const ConnectionCallback& cb) { connectionCallback_ = cb; }
    void setMessageCallback(const MessageCallback& cb) { messageCallback_ = cb; }
    void setCloseCallback(const CloseCallback& cb) { closeCallback_ = cb; }

    // 启动连接（注册到 Epoll）
    void connectEstablished();
    // 销毁连接
    void connectDestroyed();

    int fd() const { return channel_->fd(); }
    int id() const { return id_; }

private:
    // Channel 触发的内部回调
    void handleRead();
    void handleWrite();
    void handleClose();
    void handleError();

    EventLoop* loop_;
    std::unique_ptr<Channel> channel_;
    int id_;
    
    std::string inputBuffer_;
    std::string outputBuffer_;

    std::mutex sendMutex_; // 发送互斥锁
    
    ConnectionCallback connectionCallback_;
    MessageCallback messageCallback_;
    CloseCallback closeCallback_;
};