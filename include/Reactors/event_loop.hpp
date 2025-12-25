#pragma once
#include <vector>
#include <unordered_map>
#include <functional>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <string.h> // for memset
#include <memory>
#include <mutex>
#include <atomic>

#include "coroutine/Coroutine.hpp"
#include "coroutine/CoroutineList.hpp"
// #include "concurrentqueue.hpp"

namespace Reactors
{
    class EventLoop
    {
    public:
        using EventCallback = std::function<void(int)>;
        using TimerCallback = std::function<void()>;

        enum EventType
        {
            kNoneEvent = 0,
            kReadEvent = EPOLLIN,
            kWriteEvent = EPOLLOUT,
            kErrorEvent = EPOLLERR
        };

        EventLoop();
        ~EventLoop();

        // 禁止拷贝和移动
        EventLoop(const EventLoop &) = delete;
        EventLoop &operator=(const EventLoop &) = delete;
        EventLoop(EventLoop &&) = delete;
        EventLoop &operator=(EventLoop &&) = delete;

        // 运行事件循环
        void Run();

        // 停止事件循环
        void Stop();

        // 向事件循环中添加任务
        void QueueInLoop(const std::function<void()> &task);

        // 唤醒事件循环
        void WakeUp();
        int GetWakeupFd() const { return wakeup_fd_; }

        // 事件注册和注销
        void UpdateChannel(int fd, EventType events, const EventCallback &read_cb = nullptr, const EventCallback &write_cb = nullptr);
        void RemoveChannel(int fd);

    private:
        // 处理唤醒事件
        void HandleWakeup();

        // 处理任务队列
        void DoPendingTasks();

        // 恢复协程
        void ResumeCoroutines();

        // 事件循环的核心函数
        void Loop();

    public:
        // 添加协程到事件循环
        void AddCoroutine(std::shared_ptr<Core::Coroutine> coroutine);

    private:
        int epoll_fd_;              // epoll实例
        int wakeup_fd_;             // eventfd用于唤醒
        std::atomic<bool> looping_; // 事件循环是否在运行
        std::atomic<bool> quit_;    // 是否退出事件循环

        struct Channel
        {
            int fd;                       // 文件描述符
            EventType events;             // 关注的事件
            EventCallback read_callback;  // 读事件回调
            EventCallback write_callback; // 写事件回调
        };

        std::unordered_map<int, Channel> channels_;        // fd到Channel的映射
        std::vector<epoll_event> active_events_;           // 活跃事件列表
        std::vector<std::function<void()>> pending_tasks_; // 待处理任务队列
        std::mutex mutex_;                                 // 保护待处理任务队列的互斥锁

        Core::CoroutineList coroutines_; // 协程列表
        std::mutex coroutine_mutex_;     // 保护协程列表的互斥锁
    };

}