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


// pid -> 进程名缓存
static std::map<DWORD, std::wstring> g_name_cache;

std::wstring name_of(DWORD pid) {
    auto it = g_name_cache.find(pid);
    if (it != g_name_cache.end()) return it->second;   // 命中缓存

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
        printf("用法: pdh_demo.exe [刷新毫秒] [显示行数]\n");
        printf("\n");
        printf("  刷新毫秒   默认 500，最小 100\n");
        printf("  显示行数   默认 15\n");
        printf("\n");
        printf("示例:\n");
        printf("  pdh_demo.exe            500ms 刷新，显示 15 行\n");
        printf("  pdh_demo.exe 1000       1 秒刷新，显示 15 行\n");
        printf("  pdh_demo.exe 200 30     200ms 刷新，显示 30 行\n");
        return 0;
    }

    int intervalMs = argc > 1 ? atoi(argv[1]) : 500;
    int topN       = argc > 2 ? atoi(argv[2]) : 15;

    if (intervalMs < 100) intervalMs = 100;    // 别让人传 0 把 CPU 打满
    if (topN <= 0)        topN = 15;

    PDH_HQUERY   query   = nullptr;    // 「查询」句柄。是一个 HANDLE 的别名
    PDH_HCOUNTER counter = nullptr;    // 「计数器」句柄。也是 HANDLE 的别名
    PDH_HCOUNTER GPU = nullptr;

    DWORD bufSize   = 0;               // 缓冲要多大（字节），API 会回填
    DWORD itemCount = 0;               // 这一轮有多少个实例，API 会回填
    DWORD memBufSize = 0;
    DWORD memItemCount = 0;

    print_gpu_info();
    PdhOpenQueryW(nullptr, 0, &query);
    PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &counter);
    PdhAddEnglishCounterW(query, L"\\GPU Process Memory(*)\\Local Usage", 0, &GPU);

    PdhCollectQueryData(query);
    while (true) {

        HANDLE con  = GetStdHandle(STD_OUTPUT_HANDLE);
        COORD  home = { 0, 0 };

        CONSOLE_SCREEN_BUFFER_INFO info;
        GetConsoleScreenBufferInfo(con, &info);

        DWORD cells = info.dwSize.X * info.dwSize.Y;   // 整个缓冲区多少个字符格
        DWORD written = 0;
        FillConsoleOutputCharacterW(con, L' ', cells, home, &written);   // 全填空格
        FillConsoleOutputAttribute(con, info.wAttributes, cells, home, &written);  // 颜色也重置

        SetConsoleCursorPosition(con, home);
        
        PdhCollectQueryData(query);
        PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bufSize, &itemCount, nullptr);
        PdhGetFormattedCounterArrayW(GPU, PDH_FMT_DOUBLE, &memBufSize, &memItemCount, nullptr);

        std::vector<BYTE> buf(bufSize);
        std::vector<BYTE> memBuf(memBufSize);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
        auto* memItems = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(memBuf.data());
        PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bufSize, &itemCount, items);
        PdhGetFormattedCounterArrayW(GPU, PDH_FMT_DOUBLE, &memBufSize, &memItemCount, memItems);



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
        int shown = 0;
        for (auto& kv : list) {
            if (shown >= topN) break;
            shown++;
            DWORD pid = kv.first;
            double util = kv.second;
            double mem  = gpu.count(pid) ? gpu[pid] : 0.0;

            std::wstring nm = name_of(pid);

            printf("pid=%-6lu %-28ls util=%5.2f%%  mem=%7.1f MB                                       \n",
                pid,
                nm.empty() ? L"<unknown>" : nm.c_str(),
                util,
                mem / (1024.0 * 1024.0));
        }
        Sleep(intervalMs);
        if (_kbhit()) { _getch(); break; }
    }
    PdhCloseQuery(query);

    return 0;
}