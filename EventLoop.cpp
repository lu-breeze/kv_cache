#include "EventLoop.h"
#include "EpollPoller.h"
#include "Channel.h"
#include <iostream>

EventLoop::EventLoop() 
    : looping_(false), quit_(false), poller_(std::make_unique<EpollPoller>(this)) {}

EventLoop::~EventLoop() {}

void EventLoop::loop() {
    looping_ = true;
    quit_ = false;

    std::cout << "EventLoop start looping" << std::endl;

    while (!quit_) {
        activeChannels_.clear();
        // 调用 epoll_wait，超时时间 10秒
        poller_->poll(10000, &activeChannels_);

        for (Channel* channel : activeChannels_) {
            channel->handleEvent();
        }
    }

    looping_ = false;
}

void EventLoop::quit() {
    quit_ = true;
}

void EventLoop::updateChannel(Channel* channel) {
    poller_->updateChannel(channel);
}

void EventLoop::removeChannel(Channel* channel) {
    poller_->removeChannel(channel);
}