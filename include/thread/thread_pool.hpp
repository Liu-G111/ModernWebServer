#pragma once

#include "thread/milt_sync.hpp"

#include <functional>
#include <thread>
#include <vector>
#include <atomic>
#include <memory>
#include <iostream>
#include <future>
using namespace std;

using TaskType = std::function<void(void)>;
class WorkStealingPool
{
private:
    SyncQueue<TaskType> m_queue;
    size_t m_numThreads;
    std::vector<std::shared_ptr<std::thread>> m_threadgroup;
    std::atomic_bool m_running;
    std::once_flag m_flag;

    int threadIndex()
    {
        static size_t num = 0;
        return (num++ % m_numThreads);
    }

    void Start(int numthreads)
    {
        m_running = true;

        m_threadgroup.reserve(numthreads);

        for (int i = 0; i < numthreads; ++i)
        {
            auto tha = std::make_shared<std::thread>(
                &WorkStealingPool::RunInThread, this, i);
            m_threadgroup.emplace_back(tha);
        }
    }
    void RunInThread(const int index)
    {
        while (m_running)
        {
            std::deque<TaskType> taskque;
            if (m_queue.Take(&taskque, index) == 0)
            {
                for (auto &task : taskque)
                {
                    if (task)
                    {
                        task();
                    }
                }
            }
            else
            {
                int i = threadIndex();
                if (i != index && m_queue.Take(&taskque, i) == 0)
                {
                    for (auto &task : taskque)
                    {
                        if (task)
                        {
                            task();
                        }
                    }
                }
            }
        }
    }
    void StopThreadGroup()
    {
        m_queue.WaitQueueEmptyStop();
        m_running = false;
        for (auto &tha : m_threadgroup)
        {
            if (tha && tha->joinable())
            {
                tha->join();
            }
        }
        m_threadgroup.clear();
    }

public:
    WorkStealingPool(const int queue = 200, const int numthread = 8)
        : m_numThreads(numthread),
          m_queue(numthread, queue),
          m_running(false)
    {
        Start(m_numThreads);
    }
    ~WorkStealingPool()
    {
        if (m_running)
        {
            Stop();
        }
    }
    void Stop()
    {
        std::call_once(m_flag, [this]() -> void
                       { StopThreadGroup(); });
    }

    void AddTask(TaskType &&task)
    {
        if (m_queue.Put(std::forward<TaskType>(task), threadIndex()) != 0)
        {
            std::cerr << "AddTask call task : " << endl;
            task();
        }
    }
    void AddTask(const TaskType &task)
    {
        if (m_queue.Put(task, threadIndex()) != 0)
        {
            std::cerr << "AddTask call task : " << endl;
            task();
        }
    }

    template <class Func, class... Args>
    void AddTask(Func &&func, Args &&...args) // c++17
    {

        auto task = std::make_shared<std::packaged_task<void()>>(
            std::bind(std::forward<Func>(func), std::forward<Args>(args)...));
        if (m_queue.Put([task]() -> void
                        { (*task)(); }, threadIndex()) != 0)
        {
            (*task)();
        }
    }

    template <class Func, class... Args>
    auto submit(Func &&func, Args &&...args) // c++17
    {
        using RetType = decltype(func(args...));

        auto task = std::make_shared<std::packaged_task<RetType()>>(
            std::bind(std::forward<Func>(func), std::forward<Args>(args)...));
        auto result = task->get_future();
        if (m_queue.Put([task]() -> void
                        { (*task)(); }, threadIndex()) != 0)
        {
            (*task)();
        }
        return result;
    }
};

