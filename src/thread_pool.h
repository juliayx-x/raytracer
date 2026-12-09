#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

// a fixed set of worker threads that take jobs from a shared queue.
// threads are started once and reused, instead of starting new threads for every job
class thread_pool {
public:
    explicit thread_pool(int n) {
        for (int k = 0; k < n; ++k)
            workers_.emplace_back([this] { worker_loop(); });
    }

    // finish the queued jobs, then shut the workers down
    ~thread_pool() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
        }
        job_ready_.notify_all();
        for (std::thread& w : workers_)
            w.join();
    }

    // copying a pool makes no sense (who would own the threads?)
    thread_pool(const thread_pool&) = delete;
    thread_pool& operator=(const thread_pool&) = delete;

    void submit(std::function<void()> job) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            jobs_.push(std::move(job));
            ++unfinished_;
        }
        job_ready_.notify_one();   // wake one sleeping worker
    }

    // block until every submitted job has finished
    void wait() {
        std::unique_lock<std::mutex> lock(mutex_);
        all_done_.wait(lock, [this] { return unfinished_ == 0; });
    }

private:
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> jobs_;
    std::mutex mutex_;                    // protects everything below
    std::condition_variable job_ready_;   // signalled when a job is queued (or stopping)
    std::condition_variable all_done_;    // signalled when unfinished_ hits 0
    int unfinished_ = 0;                  // queued + currently running
    bool stopping_ = false;

    void worker_loop() {
        while (true) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                // sleep (no CPU used) until there's a job or we're shutting down
                job_ready_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
                if (stopping_ && jobs_.empty())
                    return;
                job = std::move(jobs_.front());
                jobs_.pop();
            }

            job();   // run it outside the lock so other workers can grab jobs meanwhile

            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (--unfinished_ == 0)
                    all_done_.notify_all();
            }
        }
    }
};

#endif
