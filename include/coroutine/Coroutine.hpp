/*
Core::Coroutine：用于表示无返回值（void）的协程任务；
Core::Task<T>：用于表示有返回值（类型为 T）的协程任务
*/
#pragma once

#include <coroutine>
#include <functional>
#include <memory>

namespace Core
{
    class Coroutine
    {
    public:
        struct promise_type
        {
            Coroutine get_return_object()
            {
                return Coroutine{std::coroutine_handle<promise_type>::from_promise(*this)};
            }

            std::suspend_always initial_suspend() { return {}; }
            std::suspend_always final_suspend() noexcept { return {}; }
            void return_void() {}
            void unhandled_exception() { std::terminate(); }
        };

        Coroutine(std::coroutine_handle<promise_type> handle)
            : handle_(handle) {}

        ~Coroutine()
        {
            if (handle_)
            {
                handle_.destroy();
                handle_ = std::coroutine_handle<promise_type>{};
            }
        }

        bool resume()
        {
            // 协程是否已经结束
            if (handle_ && !handle_.done())
            {
                handle_.resume();
                return true;
            }
            return false;
        }

        bool done() const
        {
            return !handle_ || handle_.done();
        }

        explicit operator bool() const
        {
            return static_cast<bool>(handle_);
        }

    private:
        std::coroutine_handle<promise_type> handle_;
    };

    // 协程任务封装
    template <typename T = void>
    class Task
    {
    public:
        struct promise_type
        {
            Task get_return_object()
            {
                return Task{std::coroutine_handle<promise_type>::from_promise(*this)};
            }

            std::suspend_always initial_suspend() { return {}; }
            std::suspend_always final_suspend() noexcept { return {}; }

            void return_value(T value) { value_ = value; }
            void unhandled_exception() { std::terminate(); }

            T value_;
        };

        std::coroutine_handle<promise_type> handle_;

        Task(std::coroutine_handle<promise_type> handle) : handle_(handle) {}
        ~Task()
        {
            if (handle_)
                handle_.destroy();
        }

        T get()
        {
            while (!handle_.done())
            {
                handle_.resume();
            }
            return std::move(handle_.promise().value_);
        }
    };
}