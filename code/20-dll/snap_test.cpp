#define NOMINMAX
#include <Windows.h>
#include <cstdio>

// 直接按 pid 问名字，完全不枚举
static void probe(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h == nullptr) {
        printf("pid=%-6lu 打不开  (GetLastError=%lu)\n", pid, GetLastError());
        return;
    }

    wchar_t buf[MAX_PATH] = {0};
    DWORD   sz = MAX_PATH;
    if (!QueryFullProcessImageNameW(h, 0, buf, &sz)) {
        printf("pid=%-6lu 打开了但查不到路径  (GetLastError=%lu)\n", pid, GetLastError());
        CloseHandle(h);
        return;
    }
    CloseHandle(h);

    const wchar_t* s = wcsrchr(buf, L'\\');
    printf("pid=%-6lu %ls\n", pid, s ? s + 1 : buf);
}

int main() {
    // 这些都是从 pdh_demo 输出里抄的、之前显示 <unknown> 的 pid
    DWORD pids[] = { 4, 2016, 2880, 5828, 7460, 8708, 9020,
                     9024, 9332, 9784, 15328, 15432, 16868 };
    for (DWORD pid : pids) probe(pid);
    return 0;
}
