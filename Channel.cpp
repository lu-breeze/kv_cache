#include "Channel.h"
#include "EventLoop.h"
#include <sys/epoll.h>

Channel::Channel(EventLoop* loop, int fd)
    : loop_(loop), fd_(fd), events_(0), revents_(0), index_(-1) {}

void Channel::update() {
    loop_->updateChannel(this);
}

void Channel::handleEvent() {
    // 对方关闭连接 
    if ((revents_ & EPOLLHUP) && !(revents_ & EPOLLIN)) {
        if (closeCallback_) closeCallback_();
    }

    // 错误 
    if (revents_ & EPOLLERR) {
        if (errorCallback_) errorCallback_();
    }

    // 可读，紧急数据，对端只关闭写端
    if (revents_ & (EPOLLIN | EPOLLPRI | EPOLLRDHUP)) {
        if (readCallback_) readCallback_();
    }

    // 可写 
    if (revents_ & EPOLLOUT) {
        if (writeCallback_) writeCallback_();
    }
}

void Channel::remove() {
    loop_->removeChannel(this);
}