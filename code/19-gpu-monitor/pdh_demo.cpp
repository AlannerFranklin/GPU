#define NOMINMAX
#include <Windows.h>
#include <cstdio>
#include <Pdh.h>
#include <PdhMsg.h>
#include <vector>
#include <conio.h>
#include <map>
#include <algorithm>
#include "gpuinfo.h"
#include <string>
#include <cstring>
#include "proctracker.h"


// pid -> 进程名缓存
static std::map<DWORD, std::wstring> g_name_cache;

std::wstring name_of(DWORD pid) {
    // ① ETW 缓存（最优先——名字来自内核，不受 OpenProcess 权限限制）
    std::wstring fromEtw = proctracker_name(pid);
    if (!fromEtw.empty()) return fromEtw;

    auto it = g_name_cache.find(pid);
    if (it != g_name_cache.end()) return it->second;


    std::wstring result;

    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h != nullptr) {
        wchar_t buf[MAX_PATH] = {0};
        DWORD   sz = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, buf, &sz)) {
            const wchar_t* s = wcsrchr(buf, L'\\');
            result = s ? s + 1 : buf;
        }
        CloseHandle(h);
    }

    g_name_cache[pid] = result;    // 失败也存空串，免得每轮重试
    return result;
}

int main(int argc, char** argv) {


    if (argc > 1 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        printf("Usage: pdh_demo.exe [interval_ms] [rows]\n");
        printf("\n");
        printf("  interval_ms   refresh interval, default 500, min 100\n");
        printf("  rows          max rows to show, default 15\n");
        printf("\n");
        printf("Examples:\n");
        printf("  pdh_demo.exe            500ms refresh, 15 rows\n");
        printf("  pdh_demo.exe 1000       1s refresh, 15 rows\n");
        printf("  pdh_demo.exe 200 30     200ms refresh, 30 rows\n");
        return 0;
    }

    int intervalMs = argc > 1 ? atoi(argv[1]) : 500;
    int topN       = argc > 2 ? atoi(argv[2]) : 15;

    if (intervalMs < 100) intervalMs = 100;    // 别让人传 0 把 CPU 打满
    if (topN <= 0)        topN = 15;

    bool gpuOk = print_gpu_info();
    bool etwOk = proctracker_start();

    PDH_HQUERY   query   = nullptr;    // 「查询」句柄。是一个 HANDLE 的别名
    PDH_HCOUNTER counter = nullptr;    // 「计数器」句柄。也是 HANDLE 的别名
    PDH_HCOUNTER GPU = nullptr;

    DWORD bufSize   = 0;               // 缓冲要多大（字节），API 会回填
    DWORD itemCount = 0;               // 这一轮有多少个实例，API 会回填
    DWORD memBufSize = 0;
    DWORD memItemCount = 0;

    PdhOpenQueryW(nullptr, 0, &query);
    PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &counter);
    PdhAddEnglishCounterW(query, L"\\GPU Process Memory(*)\\Local Usage", 0, &GPU);

    PdhCollectQueryData(query);
    while (true) {

        HANDLE con = GetStdHandle(STD_OUTPUT_HANDLE);

        CONSOLE_SCREEN_BUFFER_INFO info;
        bool isConsole = (GetConsoleScreenBufferInfo(con, &info) != 0);

        int visibleRows = isConsole ? (info.srWindow.Bottom - info.srWindow.Top + 1) : 30;
        int width       = isConsole ? (info.srWindow.Right  - info.srWindow.Left + 1) : 120;

        if (isConsole) {
            COORD home = { info.srWindow.Left, info.srWindow.Top };
            DWORD cells = info.dwSize.X * visibleRows;
            DWORD written = 0;
            FillConsoleOutputCharacterW(con, L' ', cells, home, &written);
            FillConsoleOutputAttribute(con, info.wAttributes, cells, home, &written);
            SetConsoleCursorPosition(con, home);
        }
        
        PdhCollectQueryData(query);
        PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bufSize, &itemCount, nullptr);
        PdhGetFormattedCounterArrayW(GPU, PDH_FMT_DOUBLE, &memBufSize, &memItemCount, nullptr);

        std::vector<BYTE> buf(bufSize);
        std::vector<BYTE> memBuf(memBufSize);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
        auto* memItems = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(memBuf.data());
        // ★ 这两个返回值必须看。
        //   如果两次调用之间 GPU 实例数变多了（比如刚打开一个程序），
        //   这里会返回 PDH_MORE_DATA —— 缓冲区装不下，itemCount 却已经被改大了。
        //   再拿 itemCount 去遍历就是一个越界读，szName 是垃圾，wcsstr 一路读到墙外。
        //   这就是「一打开 notepad 就闪退」的真正原因。
        PDH_STATUS s1 = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bufSize,    &itemCount,    items);
        PDH_STATUS s2 = PdhGetFormattedCounterArrayW(GPU,     PDH_FMT_DOUBLE, &memBufSize, &memItemCount, memItems);

        if (s1 != ERROR_SUCCESS || s2 != ERROR_SUCCESS) {
            if (_kbhit()) { _getch(); break; }
            Sleep(intervalMs);
            continue;                      // 这一帧数据不可信，整帧丢掉
        }


        std::map<DWORD, double> by_pid;
        for (DWORD i = 0;i < itemCount;i++) {
            const wchar_t* p = wcsstr(items[i].szName, L"pid_");
            if (!p) continue;
            DWORD pid = (DWORD)_wtoi(p + 4);

            auto it = by_pid.find(pid);
            if (it == by_pid.end()) by_pid[pid] = items[i].FmtValue.doubleValue;
            else it->second = std::max(it->second, items[i].FmtValue.doubleValue);
        }

        std::map<DWORD, double> gpu;
        for (DWORD i = 0; i < memItemCount; i++) {
            const wchar_t* g = wcsstr(memItems[i].szName, L"pid_");
            if (!g) continue;
            DWORD pid = (DWORD)_wtoi(g + 4);

            gpu[pid] += memItems[i].FmtValue.doubleValue;    // ← 求和就这么写
        }



        std::vector<std::pair<DWORD, double>> list(by_pid.begin(), by_pid.end());
        std::sort(list.begin(), list.end(),
                [&](const auto& a, const auto& b) {
                    if (a.second != b.second) {
                        return a.second > b.second;
                    }
                    // 平局规则：util 相同，就按 mem 降序
                    double ma = gpu.count(a.first) ? gpu[a.first] : 0.0;
                    double mb = gpu.count(b.first) ? gpu[b.first] : 0.0;
                    return ma > mb;
                });


        int limit = topN;
        int cap = visibleRows - 3;
        if (cap < 1) cap = 1;
        if (limit > cap) limit = cap;
        int shown = 0;

        for (auto& kv : list) {
            if (shown >= limit) break;
            shown++;
            DWORD pid = kv.first;
            double util = kv.second;
            double mem  = gpu.count(pid) ? gpu[pid] : 0.0;

            std::wstring nm = name_of(pid);

            printf("pid=%-6lu %-28ls util=%5.2f%%  mem=%7.1f MB\n",
                pid,
                nm.empty() ? L"<unknown>" : nm.c_str(),
                util,
                mem / (1024.0 * 1024.0));
        }

        // 不够这么多行就补空行 —— 保证每帧的物理行数完全一致
        for (int i = shown; i < limit; i++) {
            printf("%-*s\n", width - 1, "");
        }

                // 分隔线 + 状态栏
        printf("----------------------------------------------------------\n");
        printf("ETW: %-12s names: %-5zu GPU: %-8s interval: %dms   rows: %d/%d            \n",
               etwOk ? "on" : "off(admin)",
               proctracker_size(),
               gpuOk ? "on" : "no-gpu",
               intervalMs,
               shown, (int)list.size());

        Sleep(intervalMs);
        if (_kbhit()) { _getch(); break; }
    }


    proctracker_stop();
    PdhCloseQuery(query);

    return 0;
}