#define NOMINMAX
#include <Windows.h>
#include <cstdio>

// 死锁：两个线程各拿一把锁，再互相等对方的锁。
//
// 这次没有崩溃、没有异常码、没有任何报告。
// 程序会「活着但不动」——CPU 占用 0%，进程还在，就是没反应。
// 这种问题在用户那儿叫「卡住了」，在调试器里才能看出是死锁。

static CRITICAL_SECTION g_lockA;
static CRITICAL_SECTION g_lockB;

static DWORD WINAPI worker1(LPVOID) {
    printf("[线程 1] 要拿 A\n");  fflush(stdout);
    EnterCriticalSection(&g_lockA);
    printf("[线程 1] 拿到 A，睡一会儿\n");  fflush(stdout);
    Sleep(200);                                  // 给线程 2 时间去拿 B

    printf("[线程 1] 要拿 B\n");  fflush(stdout);
    EnterCriticalSection(&g_lockB);              // ← 卡在这，永远等不到
    printf("[线程 1] 拿到 B（永远不会打印）\n");  fflush(stdout);

    LeaveCriticalSection(&g_lockB);
    LeaveCriticalSection(&g_lockA);
    return 0;
}

static DWORD WINAPI worker2(LPVOID) {

    // ⚠️ 顺序必须是 B → A，和线程 1 的 A → B 相反，才构成循环等待。
    //    若两边都是 A → B，只会互相排队等 A，不会死锁（这是最初的 bug）。
    printf("[线程 2] 要拿 B\n");  fflush(stdout);
    EnterCriticalSection(&g_lockB);
    printf("[线程 2] 拿到 B，睡一会儿\n");  fflush(stdout);

    Sleep(200);                                  // 给线程 1 时间去拿 A

    printf("[线程 2] 要拿 A\n");  fflush(stdout);
    EnterCriticalSection(&g_lockA);              // ← 卡在这，永远等不到
    printf("[线程 2] 拿到 A（永远不会打印）\n");  fflush(stdout);

    LeaveCriticalSection(&g_lockA);
    LeaveCriticalSection(&g_lockB);
    return 0;
}

int main() {
    InitializeCriticalSection(&g_lockA);
    InitializeCriticalSection(&g_lockB);

    printf("=== 启动两个线程 ===\n");
    fflush(stdout);

    HANDLE t1 = CreateThread(nullptr, 0, worker1, nullptr, 0, nullptr);
    HANDLE t2 = CreateThread(nullptr, 0, worker2, nullptr, 0, nullptr);

    printf("=== 主线程等它们结束（会永远等下去）===\n");
    fflush(stdout);

    HANDLE handles[2] = { t1, t2 };
    WaitForMultipleObjects(2, handles, TRUE, INFINITE);

    printf("=== 不会到这里 ===\n");
    return 0;
}
