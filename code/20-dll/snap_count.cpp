// 对比两种进程枚举方式在【当前机器】上能看到多少进程
// 用途：验证「快照被限制」是不是公司机的特例
#define NOMINMAX
#include <Windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <cstdio>
#include <vector>

#pragma comment(lib, "psapi.lib")

int main() {
    // ---- 方式一：Toolhelp 快照 ----
    int n1 = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        printf("[Toolhelp] CreateToolhelp32Snapshot failed: %lu\n", GetLastError());
    } else {
        PROCESSENTRY32W pe = {};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do { n1++; } while (Process32NextW(snap, &pe));
        }
        printf("[Toolhelp] 进程数 = %d   (lastError=%lu)\n", n1, GetLastError());
        CloseHandle(snap);
    }

    // ---- 方式二：EnumProcesses ----
    std::vector<DWORD> pids(4096);
    DWORD needed = 0;
    if (!EnumProcesses(pids.data(), (DWORD)(pids.size() * sizeof(DWORD)), &needed)) {
        printf("[EnumProcesses] failed: %lu\n", GetLastError());
    } else {
        printf("[EnumProcesses] 进程数 = %lu\n", needed / sizeof(DWORD));
    }

    // ---- 抽样：看几个关键系统进程在不在快照里 ----
    printf("\n关键进程是否出现在 Toolhelp 快照里：\n");
    const wchar_t* names[] = { L"explorer.exe", L"dwm.exe", L"svchost.exe", L"System" };
    for (const wchar_t* want : names) {
        bool found = false;
        HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (s != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W pe = {};
            pe.dwSize = sizeof(pe);
            if (Process32FirstW(s, &pe)) {
                do {
                    if (_wcsicmp(pe.szExeFile, want) == 0) { found = true; break; }
                } while (Process32NextW(s, &pe));
            }
            CloseHandle(s);
        }
        printf("  %-14ls : %s\n", want, found ? "在" : "不在");
    }
    return 0;
}
