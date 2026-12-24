#include <cstdio>
#include <thread>
#include <queue>
#include <atomic>

class SPSCQueue {
    public:
        bool push(size_t v);
        bool pop(size_t& v);
    private:
        static constexpr int N = 8;
        size_t buf[N];
        std::atomic<size_t> head{0};
        std::atomic<size_t> tail{0};
};

bool SPSCQueue::push(size_t v) {
    size_t h = head.load(std::memory_order_relaxed);
    size_t next = (h + 1) % N;
    if (next == tail.load(std::memory_order_acquire)) {
        return false;
    }
    buf[h] = v;
    head.store(next, std::memory_order_release);
    return true;
}

bool SPSCQueue::pop(size_t& v) {
    size_t t = tail.load(std::memory_order_relaxed);
    if (t == head.load(std::memory_order_acquire)) return false;
    v = buf[t];
    tail.store((t + 1) % N, std::memory_order_release);
    return true;
}

SPSCQueue g_q;
const size_t TOTAL = 100000;
bool g_ok = true;

void producer() {
    for (size_t i = 0;i < TOTAL;i++) {
        while (!g_q.push(i)) {}
    }
}

void consumer() {
    size_t v = 0;
    for (size_t i = 0;i < TOTAL;i++) {
        while (!g_q.pop(v)) {}
        if (v != i) g_ok = false;
    }
}

int main() {
    std::thread th1(producer);
    std::thread th2(consumer);

    th1.join();
    th2.join();
    printf("ok=%d\n", g_ok);
    return g_ok ? 0 : 1;
}