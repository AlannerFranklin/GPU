#define NOMINMAX
#include <Windows.h>
#include <cstdio>
#include <vector>

// 句柄泄漏：内核对象只创建、不释放。
//
// 这次连"卡住"都没有。程序跑得飞快，输出正常，
// 唯一的变化是——进程持有的句柄数量一路往上涨。
//
// 每个句柄背后都是一个【内核对象】：事件、文件、线程、进程、互斥量……
// 它们在【内核内存】里，不在你的进程里。你的进程退出，系统才回收。
// 但只要你不关，它们就一直占着，全系统共享的那份资源就被你一个人吃掉了。

class Handle {
public:
    explicit Handle(HANDLE h) : h_(h) {}
    ~Handle() {
        if (h_ != nullptr && h_ != INVALID_HANDLE_VALUE) {
            CloseHandle(h_);
        }
    }

    // 禁止拷贝 —— 两个对象拿同一个句柄，会重复 CloseHandle
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    HANDLE get() const { return h_; }

private:
    HANDLE h_;
};


// ★ 泄漏版：句柄存进全局容器，永远不会被关闭。
//   （之前这里用了 RAII 的 Handle，析构时自动 CloseHandle，
//     结果"泄漏样例"其实一个都没漏——代码和结论相反。）
static std::vector<HANDLE> g_leaked;

int main() {
    DWORD before = 0;
    GetProcessHandleCount(GetCurrentProcess(), &before);
    printf("开始时句柄数 = %lu\n", before);
    fflush(stdout);

    // ===== 对照组：RAII 写法，每个句柄离开作用域就关 =====
    {
        const int M = 10000;
        for (int i = 0; i < M; i++) {
            Handle ev(CreateEventW(nullptr, FALSE, FALSE, nullptr));
            if (ev.get() == nullptr) break;
        }
        DWORD now = 0;
        GetProcessHandleCount(GetCurrentProcess(), &now);
        printf("[RAII 版] 创建 %d 个后，句柄数 = %lu（应基本不变）\n", M, now);
        fflush(stdout);
    }

    // ===== 泄漏版：裸句柄，从不 CloseHandle =====
    const int N = 100000;
    for (int i = 0; i < N; i++) {
        HANDLE h = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (h == nullptr) {
            printf("!!! 第 %d 次创建失败，GetLastError = %lu !!!\n",
                   i, GetLastError());
            fflush(stdout);
            break;
        }
        g_leaked.push_back(h);                  // ★ 只是存起来 —— 这就是泄漏

        if ((i + 1) % 50000 == 0) {
            DWORD now = 0;
            GetProcessHandleCount(GetCurrentProcess(), &now);
            printf("已创建 %6d 个，当前句柄数 = %lu\n", i + 1, now);
            fflush(stdout);
        }
    }

    DWORD after = 0;
    GetProcessHandleCount(GetCurrentProcess(), &after);
    printf("\n结束时句柄数 = %lu （开始时是 %lu）\n", after, before);
    printf("差值 = %lu 个句柄没有释放\n", after - before);
    printf("\n程序从头到尾【没有报过一次错】。\n");
    printf("打开任务管理器看这个进程的句柄数——它已经涨上天了。\n");
    fflush(stdout);

    printf("\n程序现在【活着但什么都不做】，句柄全占着。\n");
    printf("在 WinDbg 里按 Ctrl+Break 中断，然后敲  !handle  看看。\n");
    fflush(stdout);

    // 真实世界的句柄泄漏就是这样：程序看起来一切正常，一直在跑。
    while (true) {
        Sleep(1000);
    }

    return 0;
}
