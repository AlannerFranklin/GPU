#include <thread>
#include <queue>
#include <functional>
#include <queue>
#include <mutex>
#include <vector>
#include <atomic>
#include <condition_variable>
#include <cstdio>

class ThreadPool {
    public:
        ThreadPool(int n);
        ~ThreadPool();
        void submit(std::function<void()> f);
    private:
        void worker();
        std::vector<std::thread> threads;
        std::queue<std::function<void()>> tasks;
        std::mutex mtx;
        std::condition_variable cv;
        bool flag = false;
};

ThreadPool::ThreadPool(int n) {
    for (int i = 0;i < n;i++) {
        this->threads.emplace_back(&ThreadPool::worker, this);
    }
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lk(mtx);
        flag = true;
    }
    cv.notify_all();
    for (auto& th : threads) {
        th.join();
    }
}

void ThreadPool::submit(std::function<void()> f) {
    {
        std::lock_guard<std::mutex> lk(mtx);
        this->tasks.push(f);
    }
    cv.notify_one();
}

void ThreadPool::worker() {
    while (true) {
        std::unique_lock<std::mutex> lk(mtx);
        cv.wait(lk, [this]{ return !tasks.empty() || flag; });
        if (flag && tasks.empty()) break;
        std::function<void()> task = std::move(tasks.front()); tasks.pop();
        lk.unlock();
        task();
    }
}

int main() {
    std::atomic<int> counter{0};
    { 
        ThreadPool pool(4); 
        for (int i = 0; i < 10000; i++) 
        pool.submit([&counter] { counter++; }); 
    }
    printf("counter = %d (应为 10000)\n", counter.load());
    return counter == 10000 ? 0 : 1;
}