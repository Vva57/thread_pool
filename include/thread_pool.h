#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <iostream>
#include <memory>
#include <thread>
#include <functional>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <future>

namespace thread_pool
{

class ThreadPool
{
public:
    explicit ThreadPool(uint32_t thread_count)
        : thread_count_(thread_count),
        task_count_(0),
        is_quit_(false),
        is_available_(false) {}

    ~ThreadPool() {
        stop();
    }

    bool start();

    void stop();

    // 模板函数需定义在头文件，否则将导致链接错误
    // 提交任务（不包含返回值）
    template <typename F, typename... Args>
    void CommitTask(F&& f, Args&&... args) {
        if (is_quit_ || !is_available_) {
            return;
        }

        // 绑定为可调用对象
        auto task = std::bind(std::forward<F>(f),
                              std::forward<Args>(args)...);
        {
            std::lock_guard<std::mutex> lock(task_mutex_);
            ++task_count_;
            // 将其封装为std::function<void()>
            // 或写为task_queue_.emplace(std::move(task))，参数可隐式转换为Task类型
            task_queue_.emplace([task, this]() {
                task();
                {
                    std::unique_lock<std::mutex> lock(task_done_mutex_);
                    --task_count_;
                    if (!task_count_) {
                        task_done_cv_.notify_all();
                    }
                }
            });
        }

        task_cv_.notify_one();
    }

    // 提交任务（包含返回值）
    // std::result_of_t<F(Args...)>等同于std::result_of_t<decltype(t)(args...)>
    template <typename F, typename... Args>
    auto CommitTaskWithRet(F&& f, Args&&... args)
        -> std::shared_ptr<std::future<std::result_of_t<F(Args...)>>> {
        if (is_quit_ || !is_available_) {
            return nullptr;
        }

        using return_type = std::result_of_t<F(Args...)>;
        auto task = std::make_shared<std::packaged_task<return_type()>>
            (std::bind(std::forward<F>(f), std::forward<Args>(args)...));
        std::future<return_type> future = task->get_future();

        {
            std::lock_guard<std::mutex> lock(task_mutex_);
            ++task_count_;
            task_queue_.emplace([task, this]() {
                (*task)();
                {
                    std::unique_lock<std::mutex> lock(task_done_mutex_);
                    --task_count_;
                    if (!task_count_) {
                        task_done_cv_.notify_all();
                    }
                }
            });
        }

        task_cv_.notify_one();
        return std::make_shared<std::future<return_type>>(std::move(future));
    }

private:
    void addThread();

private:
    using ThreadPtr = std::shared_ptr<std::thread>;
    using Task = std::function<void()>;

    struct ThreadWrapper
    {
        ThreadWrapper() = default;
        ~ThreadWrapper();

        ThreadPtr ptr{ nullptr };
    };

    using ThreadWrapperPtr = std::shared_ptr<ThreadWrapper>;

private:
    std::vector<ThreadWrapperPtr> thread_vec_;
    std::queue<Task> task_queue_;

    std::mutex task_mutex_;
    std::condition_variable task_cv_;

    std::atomic<uint32_t> thread_count_;
    std::atomic<bool> is_quit_;
    std::atomic<bool> is_available_;

    // join()仅保证主线程将阻塞直至子线程结束
    // 此时工作线程未来得及执行任务即退出
    // 需额外机制保证主线程阻塞直至各任务执行完毕
    std::mutex task_done_mutex_;
    std::condition_variable task_done_cv_;
    std::atomic<uint32_t> task_count_; // 尚未完成的任务数量
};

} // namespace ThreadPool

#endif // THREAD_POOL_H
