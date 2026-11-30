#define NOMINMAX
#include <Windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <map>
#include <string>
#include <tdh.h>

// 【调试工具，暂时不调用】把一条事件的所有字段名打出来。
// 换 provider / 换事件 ID 时，先靠它看清「这个事件有哪些字段」。
void dump_event_properties(PEVENT_RECORD ev) {
    ULONG infoSize = 0;
    TdhGetEventInformation(ev, 0, nullptr, nullptr, &infoSize);

    std::vector<BYTE> infoBuf(infoSize);
    auto* info = reinterpret_cast<TRACE_EVENT_INFO*>(infoBuf.data());

    if (TdhGetEventInformation(ev, 0, nullptr, info, &infoSize) != ERROR_SUCCESS) return;

    for (ULONG i = 0; i < info->TopLevelPropertyCount; i++) {
        auto& p = info->EventPropertyInfoArray[i];
        const wchar_t* name = (const wchar_t*)((BYTE*)info + p.NameOffset);

        if (wcscmp(name, L"ImageName") == 0) {
            PROPERTY_DATA_DESCRIPTOR desc = {};
            desc.PropertyName = (ULONGLONG)(ULONG_PTR)L"ImageName";   // 按名字查
            desc.ArrayIndex   = ULONG_MAX;                             // 不是数组

            ULONG size = 0;
            TdhGetPropertySize(ev, 0, nullptr, 1, &desc, &size);       // ① 问多大

            std::vector<BYTE> val(size);
            TdhGetProperty(ev, 0, nullptr, 1, &desc, size, val.data()); // ② 取值

            // val 里是一个 UTF-16 字符串（wchar_t）
            printf("ImageName = %ls\n", (wchar_t*)val.data());
        } else {
            printf(" %ls = ...\n", name);
        }
    }
}

// 取事件负载里任意一个字段的原始字节。
// 两段式：先问大小，再让它填进来。
std::vector<BYTE> get_prop(PEVENT_RECORD ev, const wchar_t* field) {

    // ① 告诉 TDH「我要问的是哪个字段」
    PROPERTY_DATA_DESCRIPTOR desc = {};
    desc.PropertyName = (ULONGLONG)(ULONG_PTR)field;   // 字段名在参数里
    desc.ArrayIndex   = ULONG_MAX;                     // 不是数组

    // ② 第一段：问多大
    ULONG size = 0;
    if (TdhGetPropertySize(ev, 0, nullptr, 1, &desc, &size) != ERROR_SUCCESS) return {};

    // ③ 自己开内存 —— TdhGetProperty 不会帮你分配
    std::vector<BYTE> val(size);

    // ④ 第二段：填进来
    if (TdhGetProperty(ev, 0, nullptr, 1, &desc, size, val.data()) != ERROR_SUCCESS) return {};

    return val;
}

const wchar_t* process_name(DWORD pid, wchar_t* buf, DWORD bufSize) {
    wcscpy_s(buf, bufSize, L"<unknown>");              // 失败时的默认值

    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h == nullptr) return buf;                       // 打不开（System/权限）

    wchar_t path[MAX_PATH] = {0};
    DWORD   size = MAX_PATH;
    BOOL ok = QueryFullProcessImageNameW(h, 0, path, &size);

    CloseHandle(h);                                     // 成败都要关
    if (!ok) return buf;

    const wchar_t* slash = wcsrchr(path, L'\\');        // 取最后一段
    const wchar_t* name  = slash ? slash + 1 : path;
    wcsncpy_s(buf, bufSize, name, _TRUNCATE);

    return buf;
}

static std::map<DWORD, std::wstring> g_names;   // pid → 名字

void WINAPI on_event(PEVENT_RECORD ev) {
    USHORT id = ev->EventHeader.EventDescriptor.Id;
    if (id != 1 && id != 2) return;

    // 真实 pid 在负载里。EventHeader.ProcessId 是「记这条日志的进程」——
    // start 事件里那是【父进程】，不能拿来当新进程的 pid。
    auto pidBuf = get_prop(ev, L"ProcessID");
    if (pidBuf.empty()) {                        // 取不到就说出来，不要静默丢弃
        printf("[skip] id=%u  ProcessID 取不到 (header pid=%lu)\n",
               id, ev->EventHeader.ProcessId);
        return;
    }
    DWORD pid = *(DWORD*)pidBuf.data();

    if (id == 1) {                               // 启动
        std::wstring name = L"<unknown>";

        // ImageName 就在事件里，不用 OpenProcess
        auto nameBuf = get_prop(ev, L"ImageName");
        if (!nameBuf.empty()) {
            const wchar_t* path  = (const wchar_t*)nameBuf.data();
            const wchar_t* slash = wcsrchr(path, L'\\');   // 取最后一段
            name = slash ? slash + 1 : path;
        } else {
            wchar_t buf[64];                     // 负载里没有就兜底
            process_name(pid, buf, 64);
            name = buf;
        }

        g_names[pid] = name;
        printf("start %ls (pid=%lu)\n", name.c_str(), pid);
    }
    else {                                       // 退出
        auto it = g_names.find(pid);
        printf("stop %ls (pid=%lu)\n",
               it != g_names.end() ? it->second.c_str() : L"<unknown>", pid);
        if (it != g_names.end()) g_names.erase(it);   // 清掉，防止 map 无限涨
    }
}

BOOL WINAPI on_ctrl(DWORD type) {
    if (type != CTRL_C_EVENT && type != CTRL_CLOSE_EVENT) return FALSE;

    // handler 在另一个线程上跑，不能碰主线程的局部变量 —— 自己准备缓冲
    const int BUFSIZE = sizeof(EVENT_TRACE_PROPERTIES) + 2 * MAX_PATH * sizeof(wchar_t);
    std::vector<BYTE> buf(BUFSIZE);
    auto* p = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(buf.data());
    ZeroMemory(p, BUFSIZE);
    p->Wnode.BufferSize  = BUFSIZE;
    p->LoggerNameOffset  = sizeof(EVENT_TRACE_PROPERTIES);

    printf("\n[ctrl-c] stopping session...\n");
    ControlTraceW(0, L"GpuMonitorSession", p, EVENT_TRACE_CONTROL_STOP);
    return TRUE;
}

int main(int argc, char** argv) {
    // 存活秒数可传参（验证时可给 60，方便在另一个窗口查 logman）
    int seconds = argc > 1 ? atoi(argv[1]) : 15;
    const wchar_t* SESSION_NAME = L"GpuMonitorSession";

    const int BUFSIZE = sizeof(EVENT_TRACE_PROPERTIES) + 2 * MAX_PATH * sizeof(wchar_t);
    std::vector<BYTE> propsBuf(BUFSIZE);
    auto* props = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(propsBuf.data());

    auto fill_props = [&] () {
        ZeroMemory(props, BUFSIZE);
        props->Wnode.BufferSize = BUFSIZE;
        props->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
        props->LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
        props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
    };

    fill_props();
    ControlTrace(0, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);

    fill_props();
    TRACEHANDLE session = 0;
    ULONG err = StartTraceW(&session, SESSION_NAME, props);
    if (err != ERROR_SUCCESS) {
        printf("StartTrace failed: %lu\n", err);
        return 1;
    }

    printf("session start\n");

    static const GUID KERNEL_PROCESS =
        { 0x22FB2CD6, 0x0E7B, 0x422B, { 0xA0, 0xC7, 0x2F, 0xAD, 0x1F, 0xD0, 0xE7, 0x16 } };

    ULONG err2 = EnableTraceEx2(
        session,
        &KERNEL_PROCESS,
        EVENT_CONTROL_CODE_ENABLE_PROVIDER,
        TRACE_LEVEL_INFORMATION,
        0,
        0,
        0,
        nullptr
    );

    if (err2 != ERROR_SUCCESS) {
        printf("EnableTraceEx2 failed: %lu\n", err2);
        fill_props();
        ControlTraceW(session, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);   // ← 先停
        return 1;
    }

    printf("provider enabled, %ds\n", seconds);

    // --- 自检：用 QUERY 确认会话此刻真的存在（不依赖第二个窗口的权限）---
    // QUERY 不会修改会话，只是把当前状态填进 props
    fill_props();
    ULONG q = ControlTraceW(session, SESSION_NAME, props, EVENT_TRACE_CONTROL_QUERY);
    if (q == ERROR_SUCCESS) {
        printf("session query: RUNNING  buffers=%lu free=%lu eventsLost=%lu\n",
               props->NumberOfBuffers, props->FreeBuffers, props->EventsLost);
    } else {
        printf("session query failed: %lu\n", q);
    }

        // ---- 第 4 步：接上消费者 ----
    // 这个结构体告诉 OpenTrace「怎么消费」
    EVENT_TRACE_LOGFILEW logfile = {};
    logfile.LoggerName          = (LPWSTR)SESSION_NAME;   // 消费哪个会话
    logfile.ProcessTraceMode    = PROCESS_TRACE_MODE_REAL_TIME      // 实时
                                | PROCESS_TRACE_MODE_EVENT_RECORD;  // 新式回调
    logfile.EventRecordCallback = on_event;               // 事件来了调谁

    TRACEHANDLE trace = OpenTraceW(&logfile);
    if (trace == INVALID_PROCESSTRACE_HANDLE) {
        printf("OpenTrace failed: %lu\n", GetLastError());
        fill_props();
        ControlTraceW(session, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);
        return 1;
    }
    printf("trace opened, waiting for events...\n");

    SetConsoleCtrlHandler(on_ctrl, TRUE);

    ProcessTrace(&trace, 1, nullptr, nullptr);

    printf("ProcessTrace returned\n");
    CloseTrace(trace);


    fill_props();
    ControlTraceW(session, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);
    printf("session stop\n");

    return 0;
}