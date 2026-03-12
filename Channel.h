#pragma once
#include <functional>
#include <memory>
#include <sys/epoll.h>

class EventLoop; 

class Channel {
public:
    using EventCallback = std::function<void()>;

    Channel(EventLoop* loop, int fd);
    ~Channel() = default;

    void handleEvent();

    void setReadCallback(EventCallback cb) { readCallback_ = std::move(cb); }
    void setWriteCallback(EventCallback cb) { writeCallback_ = std::move(cb); }
    void setErrorCallback(EventCallback cb) { errorCallback_ = std::move(cb); }
    void setCloseCallback(EventCallback cb) { closeCallback_ = std::move(cb); }

    void enableReading() { events_ |= EPOLLIN; update(); }
    void disableReading() { events_ &= ~EPOLLIN; update(); }
    void enableWriting() { events_ |= EPOLLOUT; update(); }
    void disableWriting() { events_ &= ~EPOLLOUT; update(); }
    void disableAll() { events_ = 0; update(); }

    bool isNoneEvent() const { return events_ == 0; }
    bool isWriting() const { return events_ & EPOLLOUT; }
    bool isReading() const { return events_ & EPOLLIN; }

    int fd() const { return fd_; }
    int events() const { return events_; }
    void set_revents(int revt) { revents_ = revt; } // 供 Poller 调用

    int index() { return index_; }
    void set_index(int idx) { index_ = idx; }

      void remove();
      
    EventLoop* ownerLoop() { return loop_; }

private:
    void update(); // 调用 loop_->updateChannel(this)

    EventLoop* loop_;
    const int fd_;
    int events_;  // 用户关心的事件
    int revents_; // epoll 返回的实际发生的事件
    int index_;   // 在 Poller 中的状态（kNew, kAdded, kDeleted）

    EventCallback readCallback_;
    EventCallback writeCallback_;
    EventCallback errorCallback_;
    EventCallback closeCallback_;
};