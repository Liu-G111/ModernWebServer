#pragma once

#include <assert.h>

#include <iostream>
#include <deque>
#include <vector>
#include <mutex>
#include <condition_variable>
using namespace std;

#ifndef MiltSync_HPP
#define MiltSync_HPP

    static const size_t MaxTaskCount = 500;
    template <class T>
    class SyncQueue
    {
    private:
        // std::deque<T> m_queue; // list
        std::vector<std::deque<T>> m_queue;
        size_t m_bucketSize; // 8
        size_t m_maxSize;    // 500
        mutable std::mutex m_mutex;
        std::condition_variable m_notEmpty; //
        std::condition_variable m_notFull;  //
        std::condition_variable m_waitStop;

        bool m_needStop; // true stop;
        int m_waitTime;  // ms;
        bool isFull(const int index) const
        {
            bool full = m_queue[index].size() >= m_maxSize;
            return full;
        }
        bool isEmpty(const int index) const
        {
            bool empty = m_queue[index].empty();
            return empty;
        }

        template <class F>
        int Add(F &&task, const int index)
        {
            // m_waitTime;
            std::unique_lock<std::mutex> locker(m_mutex);

            // m_notFull.wait(locker, [this]() -> bool
            //                { return m_needStop || !isFull(); });
            while (!m_needStop && isFull(index))
            {
                auto tag = m_notFull.wait_for(locker, std::chrono::milliseconds(m_waitTime));
                if (tag == std::cv_status::timeout)
                {
                    return -1;
                }
            }
            // auto tag = m_notFull.wait_for(locker,
            //                               std::chrono::milliseconds(m_waitTime),
            //                               [this]() -> bool
            //                               {
            //                                   return m_needStop || !isFull();
            //                               });
            //  1) 2) 3）4）

            if (m_needStop)
            {
                return -2;
            }

            // m_queue.push_back(std::forward<F>(task));
            m_queue[index].emplace_back(std::forward<F>(task));
            m_notEmpty.notify_all();
            return 0;
        }

    public:
        SyncQueue(int bucketsize = 8, int maxsize = MaxTaskCount, int waitTime = 1)
            : m_bucketSize(bucketsize),
              m_maxSize(maxsize),
              m_waitTime(waitTime), // 10ms
              m_needStop(false)
        {
            m_queue.resize(m_bucketSize);
        }
        ~SyncQueue()
        {
            if (!m_needStop)
            {
                Stop();
            }
        }
        int Put(const T &task, const int index)
        {
            return Add(task, index);
        }
        int Put(T &&task, const int index)
        {
            return Add(std::forward<T>(task), index);
        }

        int Take(std::deque<T> *pdeq, const int index)
        {
            assert(pdeq != nullptr);
            std::unique_lock<std::mutex> locker(m_mutex);
            // m_notEmpty.wait(locker, [this]() -> bool
            //                 { return m_needStop || !isEmpty(); });
            while (!m_needStop && isEmpty(index))
            {
                auto tag = m_notEmpty.wait_for(locker, std::chrono::milliseconds(m_waitTime));
                if (std::cv_status::timeout == tag)
                {
                    return -1;
                }
            }
            if (m_needStop)
            {
                return -2;
            }
            *pdeq = std::move(m_queue[index]);
            m_notFull.notify_all();
            m_waitStop.notify_all();
            return 0;
        }
        int Take(T *ps, const int index)
        {
            assert(ps != nullptr);
            std::unique_lock<std::mutex> locker(m_mutex);
            // m_notEmpty.wait(locker, [this]() -> bool
            //                { return m_needStop || !isEmpty(); });

            while (!m_needStop && isEmpty(index))
            {
                auto tag = m_notEmpty.wait_for(locker, std::chrono::milliseconds(m_waitTime));
                if (std::cv_status::timeout == tag)
                {
                    return -1;
                }
            }
            if (m_needStop)
            {
                return -2;
            }
            *ps = m_queue[index].front();
            m_queue[index].pop_front();
            m_notFull.notify_all();
            m_waitStop.notify_all();
            return 0;
        }
        void Stop()
        {
            {
                std::unique_lock<std::mutex> locker(m_mutex);
                m_needStop = true;
                cout << "m_queue size: " << m_queue.size() << endl;
            }
            m_notFull.notify_all();
            m_notEmpty.notify_all();
        }
        void WaitQueueEmptyStop()
        {
            std::unique_lock<std::mutex> locker(m_mutex);

            for (int i = 0; i < m_bucketSize; ++i)
            {
                while (!isEmpty(i))
                {
                    m_waitStop.wait_for(locker, std::chrono::milliseconds(m_waitTime));
                }
            }
            m_needStop = true;
            m_notFull.notify_all();
            m_notEmpty.notify_all();
        }
        bool Empty(const int index) const
        {
            std::unique_lock<std::mutex> locker(m_mutex);
            return m_queue[index].empty();
        }
        bool Full(const int index) const
        {
            std::unique_lock<std::mutex> locker(m_mutex);
            return m_queue[index].size() >= m_maxSize;
        }
        size_t Size(const int index) const
        {
            std::unique_lock<std::mutex> locker(m_mutex);
            return m_queue[index].size();
        }
        size_t Count(const int index) const
        {
            return m_queue[index].size();
        }
        size_t TotalCount() const
        {
            std::unique_lock<std::mutex> locker(m_mutex);
            size_t total = 0;
            for (int i = 0; i < m_bucketSize; ++i)
            {
                total += m_queue[i].size();
            }
            return total;
        }
    };


#endif