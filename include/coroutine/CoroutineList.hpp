#pragma once
#include <vector>
#include <memory>
#include "Coroutine.hpp"

namespace Core
{
    class CoroutineList
    {
    public:
        using CoroutinePtr = std::shared_ptr<Coroutine>;

        // 添加协程到列表
        void push_back(const CoroutinePtr& coroutine)
        {
            coroutines_.push_back(coroutine);
        }

        // 交换两个CoroutineList的内容
        void swap(CoroutineList& other)
        {
            coroutines_.swap(other.coroutines_);
        }

        // 清空协程列表
        void clear()
        {
            coroutines_.clear();
        }

        // 获取协程数量
        size_t size() const
        {
            return coroutines_.size();
        }

        // 检查是否为空
        bool empty() const
        {
            return coroutines_.empty();
        }

        // 恢复所有未完成的协程
        void resume_all()
        {
            std::vector<CoroutinePtr> remaining;
            for (auto& coroutine : coroutines_)
            {
                if (coroutine && !coroutine->done())
                {
                    coroutine->resume();
                    if (!coroutine->done())
                    {
                        remaining.push_back(coroutine);
                    }
                }
            }
            coroutines_.swap(remaining);
        }

        // 遍历协程列表（只读）
        template <typename Func>
        void for_each(Func func) const
        {
            for (const auto& coroutine : coroutines_)
            {
                func(coroutine);
            }
        }

        // 遍历协程列表（可修改）
        template <typename Func>
        void for_each(Func func)
        {
            for (auto& coroutine : coroutines_)
            {
                func(coroutine);
            }
        }

        // 获取迭代器
        std::vector<CoroutinePtr>::iterator begin()
        {
            return coroutines_.begin();
        }

        std::vector<CoroutinePtr>::iterator end()
        {
            return coroutines_.end();
        }

        std::vector<CoroutinePtr>::const_iterator begin() const
        {
            return coroutines_.begin();
        }

        std::vector<CoroutinePtr>::const_iterator end() const
        {
            return coroutines_.end();
        }

    private:
        std::vector<CoroutinePtr> coroutines_;
    };
}