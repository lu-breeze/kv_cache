#pragma once
#include <vector>
#include <sys/epoll.h>
#include <unordered_map>

class Channel;
class EventLoop;

class EpollPoller {
public:
    using ChannelList = std::vector<Channel*>;

    EpollPoller(EventLoop* loop);
    ~EpollPoller();

    // 等待事件
    void poll(int timeoutMs, ChannelList* activeChannels);

    // 更新/添加/删除 Channel
    void updateChannel(Channel* channel);
    void removeChannel(Channel* channel);

private:
    // 填入连接
    void fillActiveChannels(int numEvents, ChannelList* activeChannels) const;
    // 封装 epoll_ctl
    void update(int operation, Channel* channel);

    static const int kInitEventListSize = 16;

    int epollfd_;
    using EventList = std::vector<epoll_event>;
    EventList events_;
    
    // 记录 fd 到 Channel 的映射
    std::unordered_map<int, Channel*> channels_; 
    EventLoop* ownerLoop_;
};