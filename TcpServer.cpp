#include "TcpServer.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <cstring>
#include <iostream>

void set_non_blocking_s(int fd) {
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
}

TcpServer::TcpServer(EventLoop* loop, int port)
    : loop_(loop), port_(port), nextConnId_(0) {
    
    // 1. 创建 socket
    listenFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    
    bind(listenFd_, (sockaddr*)&addr, sizeof(addr));
    listen(listenFd_, SOMAXCONN);
    set_non_blocking_s(listenFd_);

    // 2. 初始化 Acceptor Channel
    acceptorChannel_ = std::make_unique<Channel>(loop_, listenFd_);
    acceptorChannel_->setReadCallback([this](){
        sockaddr_in client_addr;
        socklen_t len = sizeof(client_addr);
        int connfd = ::accept(listenFd_, (sockaddr*)&client_addr, &len);
        if (connfd >= 0) {
            set_non_blocking_s(connfd);
            newConnection(connfd);
        }
    });
}

TcpServer::~TcpServer() {
    ::close(listenFd_);
}

void TcpServer::start() {
    // 启动监听
    loop_->updateChannel(acceptorChannel_.get());
    acceptorChannel_->enableReading();
    std::cout << "TcpServer started on port " << port_ << std::endl;
}

void TcpServer::newConnection(int sockfd) {
    char buf[64];
    int connId = nextConnId_++;
    snprintf(buf, sizeof(buf), "#%d", connId);
    std::string connName = buf;
    
    std::cout << "New Connection Created: " << connName << std::endl;

    TcpConnection::Ptr conn = std::make_shared<TcpConnection>(loop_, sockfd, connId);
    connections_[connName] = conn; // Server 持有 shared_ptr，防止析构

    conn->setConnectionCallback(connectionCallback_);
    conn->setMessageCallback(messageCallback_);
    conn->setCloseCallback(std::bind(&TcpServer::removeConnection, this, std::placeholders::_1));
    
    conn->connectEstablished();
}

void TcpServer::removeConnection(const TcpConnection::Ptr& conn) {
    char buf[64];
    snprintf(buf, sizeof(buf), "#%d", conn->id());
    std::string connName = buf;
    
    std::cout << "TcpServer remove connection: " << connName << std::endl;
    
    size_t n = connections_.erase(connName);
    // 此时引用计数减 1。如果之前正在执行 handleEvent，引用计数不为 0，
    // 直到 handleEvent 结束，shared_ptr 析构，Socket 才会真正 close。
}