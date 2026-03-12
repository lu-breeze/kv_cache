#include "TcpConnection.h"
#include <sys/socket.h>
#include <cstring>

TcpConnection::TcpConnection(EventLoop* loop, int fd, int id)
    : loop_(loop),
      channel_(new Channel(loop, fd)),
      id_(id) {
    // 此时对象还未被 shared_ptr 托管，且使用 shared_from_this() 可能会导致循环引用
    channel_->setReadCallback(std::bind(&TcpConnection::handleRead, this));
    channel_->setWriteCallback(std::bind(&TcpConnection::handleWrite, this));
    channel_->setCloseCallback(std::bind(&TcpConnection::handleClose, this));
    channel_->setErrorCallback(std::bind(&TcpConnection::handleError, this));
}

TcpConnection::~TcpConnection() {
    std::cout << "TcpConnection::dtor[" <<  id_ << "] at " << this << " fd=" << channel_->fd() << std::endl;
    ::close(channel_->fd()); // RAII 关闭 fd
}

void TcpConnection::connectEstablished() {
    channel_->enableReading(); // 注册 EPOLLIN
    if (connectionCallback_) connectionCallback_(shared_from_this());
}

void TcpConnection::connectDestroyed() {
    channel_->disableAll();
    channel_->remove(); // 从 Poller 中移除
}

void TcpConnection::handleRead() {
    char buf[65536];
    ssize_t n = ::read(channel_->fd(), buf, sizeof(buf));
    if (n > 0) {
        inputBuffer_.append(buf, n);
        // 数据读到了 inputBuffer_，通知用户层处理（解析 RESP）
        if (messageCallback_) {
            messageCallback_(shared_from_this(), inputBuffer_);
        }
    } else if (n == 0) {
        handleClose();
    } else {
        handleError();
    }
}

void TcpConnection::send(const std::string& message) {
    if (channel_->index() == 2) { // kDeleted 
        return; 
    }

    std::lock_guard<std::mutex> lock(sendMutex_);

    ssize_t nwrote = 0;
    size_t remaining = message.size();
    bool faultError = false;

    // 如果当前没有正在积压的数据，且 Channel 没有在关注写事件
    if (!channel_->isWriting() && outputBuffer_.empty()) {
        nwrote = ::write(channel_->fd(), message.data(), message.size());
        if (nwrote >= 0) {
            remaining = message.size() - nwrote;
            if (remaining == 0) {
                // 发送完毕
            }
        } else { 
            nwrote = 0;
            if (errno != EWOULDBLOCK) { // 内核缓冲区满
                if (errno == EPIPE || errno == ECONNRESET) {
                    faultError = true; 
                    handleError();
                    return;
                }
            }
        }
    }

    // 如果刚才没有一次性发完，把剩余的数据追加到 outputBuffer_
    // 并且开始监听 EPOLLOUT 事件
    if (!faultError && remaining > 0) {
        outputBuffer_.append(message.data() + nwrote, remaining);
        if (!channel_->isWriting()) {
            channel_->enableWriting(); // 注册 EPOLLOUT
        }
    }
}

void TcpConnection::handleWrite() {

    std::lock_guard<std::mutex> lock(sendMutex_);
    
    if (channel_->isWriting()) {
        ssize_t n = ::write(channel_->fd(), outputBuffer_.data(), outputBuffer_.size());
        
        if (n > 0) {
            outputBuffer_.erase(0, n); 
            
            // 如果发送缓冲区为空，说明积压的数据都发完了
            if (outputBuffer_.empty()) {
                channel_->disableWriting(); 
            }
        } else {
            std::cerr << "TcpConnection::handleWrite error" << std::endl;
        }
    } else {
        std::cout << "Connection fd=" << channel_->fd() << " is down, no more writing" << std::endl;
    }
}

void TcpConnection::handleClose() {
    std::cout << "TcpConnection::handleClose state=closed" << std::endl;
    channel_->disableAll();
    // 通知 Server 移除这个 connection 
    if (closeCallback_) { 
        // guard 确保 CloseCallback 执行完前对象不被销毁
        auto guard = shared_from_this();
        closeCallback_(guard); 
    }
}

void TcpConnection::handleError() {
    int err = errno; 
    std::cerr << "TcpConnection::handleError errno=" << err
              << " msg=" << std::strerror(err) << std::endl;
    handleClose(); 
}

void TcpConnection::shutdown() {
    // 优雅关闭写端
    ::shutdown(channel_->fd(), SHUT_WR);
}