#define NOMINMAX
#include <Windows.h>
#include <cstdio>
#include <psapi.h>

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
        // 先枚举出真实存在的 pid，取前 15 个来试
    DWORD buf[4096] = {0};
    DWORD needed = 0;
    EnumProcesses(buf, sizeof(buf), &needed);
    DWORD n = needed / sizeof(DWORD);

    for (DWORD i = 0; i < n && i < 15; i++) probe(buf[i]);
    return 0;
}
