#pragma once
#include <atomic>
#include <condition_variable>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace orbit {
// Persistent workers. The caller consumes the same queue as the other n-1 threads.
class Pool {
    std::mutex mu;
    std::condition_variable wake, done;
    std::vector<std::thread> workers;
    std::function<void(int)> task;
    std::atomic<int> cursor{0};
    int count=0, epoch=0, pending=0;
    bool shutdown=false;
    std::exception_ptr failure;

    void drain() {
        try {
            for (;;) {
                int i=cursor.fetch_add(1,std::memory_order_relaxed);
                if (i>=count) break;
                task(i);
            }
        } catch (...) {
            std::lock_guard guard(mu);
            if (!failure) failure=std::current_exception();
        }
    }
    void loop() {
        int seen=0;
        for (;;) {
            std::unique_lock lock(mu);
            wake.wait(lock,[&]{return shutdown || epoch!=seen;});
            if (shutdown) return;
            seen=epoch;
            lock.unlock();
            drain();
            lock.lock();
            if (--pending==0) done.notify_one();
        }
    }
public:
    explicit Pool(int n) {
        for (int i=1;i<n;i++) workers.emplace_back([this]{loop();});
    }
    int size() const {return int(workers.size())+1;}
    void run(int jobs,std::function<void(int)> fn) {
        {
            std::lock_guard guard(mu);
            count=jobs; cursor=0; task=std::move(fn); failure=nullptr;
            pending=size()-1; ++epoch;
        }
        wake.notify_all();
        drain();
        std::unique_lock lock(mu);
        done.wait(lock,[&]{return pending==0;});
        task={};
        if (failure) std::rethrow_exception(failure);
    }
    ~Pool(){
        {std::lock_guard guard(mu); shutdown=true;}
        wake.notify_all();
        for(auto& t:workers) t.join();
    }
};
}
