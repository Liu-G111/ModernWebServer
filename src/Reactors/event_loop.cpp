#include "Reactors/event_loop.hpp"
#include <iostream>
#include "log/Logger.hpp"

namespace Reactors
{
    EventLoop::EventLoop()
        : epoll_fd_(epoll_create1(EPOLL_CLOEXEC)),
          wakeup_fd_(eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC)),
          looping_(false),
          quit_(false),
          active_events_(16)
    {
        UpdateChannel(wakeup_fd_, kReadEvent, [this](int)
                      { HandleWakeup(); });
    }

    EventLoop::~EventLoop()
    {
        close(epoll_fd_);
        close(wakeup_fd_);
    }

    void EventLoop::Run()
    {
        looping_ = true;
        quit_ = false;
        Loop();
        looping_ = false;
    }

    void EventLoop::Stop()
    {
        quit_ = true;
        if (looping_)
        {
            WakeUp();
        }
    }

    void EventLoop::QueueInLoop(const std::function<void()> &task)
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            pending_tasks_.push_back(task);
        }
        WakeUp();
    }

    void EventLoop::WakeUp()
    {
        uint64_t one = 1;
        write(wakeup_fd_, &one, sizeof(one));
    }

    // 事件注册
    void EventLoop::UpdateChannel(int fd, EventType events, const EventCallback &read_cb, const EventCallback &write_cb)
    {
        struct epoll_event ev;
        memset(&ev, 0, sizeof(ev));
        ev.data.fd = fd;
        ev.events = static_cast<uint32_t>(events);

        auto it = channels_.find(fd);
        if (it == channels_.end())
        {
            channels_[fd] = {fd, events, read_cb, write_cb};
            epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, fd, &ev);
        }
        else
        {
            it->second.events = events;
            it->second.read_callback = read_cb;
            it->second.write_callback = write_cb;
            epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev);
        }
    }

    // 事件注销
    void EventLoop::RemoveChannel(int fd)
    {
        auto it = channels_.find(fd);
        if (it != channels_.end())
        {
            epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr);
            channels_.erase(it);
        }
    }

    // 处理唤醒事件
    void EventLoop::HandleWakeup()
    {
        uint64_t one = 0;
        read(wakeup_fd_, &one, sizeof(one));
    }

    // 处理挂起任务
    void EventLoop::DoPendingTasks()
    {
        std::vector<std::function<void()>> tasks;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            tasks.swap(pending_tasks_);
        }

        for (const auto &task : tasks)
        {
            task();
        }
    }

    // 恢复协程
    void EventLoop::ResumeCoroutines()
    {
        Core::CoroutineList coroutines;
        {
            std::lock_guard<std::mutex> lock(coroutine_mutex_);
            coroutines.swap(coroutines_);
        }

        coroutines.resume_all();

        // 将未完成的协程重新添加回列表
        if (!coroutines.empty())
        {
            std::lock_guard<std::mutex> lock(coroutine_mutex_);
            for (auto &coroutine : coroutines)
            {
                if (coroutine && !coroutine->done())
                {
                    coroutines_.push_back(coroutine);
                }
            }
        }
    }

    // 添加协程到事件循环
    void EventLoop::AddCoroutine(std::shared_ptr<Core::Coroutine> coroutine)
    {
        {
            std::lock_guard<std::mutex> lock(coroutine_mutex_);
            coroutines_.push_back(coroutine);
        }
        WakeUp(); // 唤醒事件循环以处理新协程
    }

    // 事件循环 核心函数
    void EventLoop::Loop()
    {
        //LOG_DEBUG << "EventLoop::Loop() start";
        while (!quit_)
        {
            int num_events = epoll_wait(epoll_fd_, active_events_.data(), static_cast<int>(active_events_.size()), 100);
            // LOG_DEBUG << "EventLoop::Loop() epoll_wait() return " << num_events;

            if (num_events > 0)
            {
                // 处理活跃事件
                for (int i = 0; i < num_events; ++i)
                {
                    int fd = active_events_[i].data.fd;
                    auto it = channels_.find(fd);
                    if (it != channels_.end())
                    {
                        uint32_t revents = active_events_[i].events;
                        if (revents & EPOLLIN && it->second.read_callback)
                        {
                            it->second.read_callback(fd);
                        }
                        if (revents & EPOLLOUT && it->second.write_callback)
                        {
                            it->second.write_callback(fd);
                        }
                        if (revents & EPOLLERR)
                        {
                            if (it->second.read_callback)
                                it->second.read_callback(fd);
                            else if (it->second.write_callback)
                                it->second.write_callback(fd);
                        }
                    }
                }

                // 扩容
                if (static_cast<size_t>(num_events) == active_events_.size())
                {
                    active_events_.resize(active_events_.size() * 2);
                }
            }
            else if (num_events == -1)
            {
                // 处理错误
                continue;
            }

            // 处理待处理任务
            DoPendingTasks();

            // 恢复协程
            ResumeCoroutines();
        }
    }

}