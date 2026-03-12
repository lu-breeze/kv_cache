#pragma once
#include <vector>
#include <memory>

class EpollPoller;
class Channel;

class EventLoop {
public:
    using ChannelList = std::vector<Channel*>;

    EventLoop();
    ~EventLoop();

    void loop();
    void quit();

    void updateChannel(Channel* channel);
    void removeChannel(Channel* channel);

private:
    bool looping_;
    bool quit_;
    
    std::unique_ptr<EpollPoller> poller_;
    ChannelList activeChannels_;
};