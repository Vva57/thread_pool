#include "../include/thread_pool.h"

namespace thread_pool
{

bool ThreadPool::start()
{
    if (is_available_) {
        return false;
    }

    is_available_ = true;
    for (int i = 0; i < thread_count_; ++i) {
        addThread();
    }
    return true;
}

void ThreadPool::stop()
{
    {
        std::unique_lock<std::mutex> lock(task_done_mutex_);
        task_done_cv_.wait(lock, [this]() {
            return !task_count_;
        });
    }

    if (is_available_) {
        is_quit_ = true;
        task_cv_.notify_all();
        is_available_ = false;
    }

    thread_vec_.clear();
}

void ThreadPool::addThread()
{
    ThreadWrapperPtr thread_wrapper_ptr = std::make_shared<ThreadWrapper>();

    auto func = [this]() {
        while (1) {
            Task task;

            {
                std::unique_lock<std::mutex> lock(task_mutex_);
                task_cv_.wait(lock, [this]() {
                    return is_quit_ || (!task_queue_.empty());
                });

                if (is_quit_) {
                    break;
                }

                task = std::move(task_queue_.front());
                task_queue_.pop();
            }

            task();
        }
    };

    // 线程一旦构造即启动
    thread_wrapper_ptr->ptr = std::make_shared<std::thread>(std::move(func));
    thread_vec_.emplace_back(std::move(thread_wrapper_ptr));
}

ThreadPool::ThreadWrapper::~ThreadWrapper()
{
    if (ptr && ptr->joinable()) {
        ptr->join();
    }
}

}
