// etw_exam.cpp —— 第 20 周 ETW 五步（空手验收）
//
// 目标：跑通一个最简的 ETW 实时会话 —— 收到 Kernel-Process 的事件 id 并打印。
//
// 要你自己填的五个 TODO：
//   ① 建会话
//   ② 开 provider
//   ③ 接消费者（填 EVENT_TRACE_LOGFILEW + OpenTraceW）
//   ④ 收事件
//   ⑤ 收尾（关 trace）
//
// 可以查：函数签名、参数含义、结构体字段名。
// 不许打开 etw_demo.cpp / proctracker.cpp。

#define NOMINMAX
#include <Windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <cstdio>
#include <vector>

static const wchar_t* SESSION_NAME = L"EtwExamSession";

// Microsoft-Windows-Kernel-Process
static const GUID KERNEL_PROCESS =
    { 0x22FB2CD6, 0x0E7B, 0x422B, { 0xA0, 0xC7, 0x2F, 0xAD, 0x1F, 0xD0, 0xE7, 0x16 } };

// 事件来了就打印 id
void WINAPI on_event(PEVENT_RECORD ev) {
    printf("event id=%u\n", ev->EventHeader.EventDescriptor.Id);
}

// ── 脚手架：props 的填法（这段给你，不算考点）──────────────────
static const int BUFSIZE =
    sizeof(EVENT_TRACE_PROPERTIES) + 2 * MAX_PATH * sizeof(wchar_t);

static void fill_props(EVENT_TRACE_PROPERTIES* p) {
    ZeroMemory(p, BUFSIZE);
    p->Wnode.BufferSize = BUFSIZE;
    p->Wnode.Flags      = WNODE_FLAG_TRACED_GUID;
    p->LogFileMode      = EVENT_TRACE_REAL_TIME_MODE;
    p->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
}

// ── 脚手架：5 秒后停会话，让 ProcessTrace 返回 ─────────────────
static DWORD WINAPI stopper(LPVOID) {
    Sleep(5000);
    std::vector<BYTE> buf(BUFSIZE);
    auto* p = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(buf.data());
    fill_props(p);
    ControlTraceW(0, SESSION_NAME, p, EVENT_TRACE_CONTROL_STOP);
    return 0;
}

int main() {
    std::vector<BYTE> propsBuf(BUFSIZE);
    auto* props = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(propsBuf.data());

    // 清残留（这句给了，不算考点）
    fill_props(props);
    ControlTraceW(0, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);

    // ══════════════════════════════════════════════════════════════
    //  ↓ 下面五个 TODO 你来填 ↓
    // ══════════════════════════════════════════════════════════════

    // ① 建会话
    TRACEHANDLE session = 0;
    // TODO ①
    ULONG StartTraceW(
        PTRACEHANDLE TraceHandle,
        PCWSTR InstanceName,
        PEVENT_TRACE_PROPERTIES Properties
    );
    if (StartTraceW(&session, SESSION_NAME, props) != ERROR_SUCCESS) return 1;

    // ② 开 provider
    // TODO ②
    ULONG EnableTraceEx2(
        TRACEHANDLE TraceHandle,      // session
        LPCGUID     ProviderId,       // &KERNEL_PROCESS
        ULONG       ControlCode,      // EVENT_CONTROL_CODE_ENABLE_PROVIDER
        UCHAR       Level,            // TRACE_LEVEL_INFORMATION
        ULONGLONG   MatchAnyKeyword,  // 0
        ULONGLONG   MatchAllKeyword,  // 0
        ULONG       Timeout,          // 0
        PENABLE_TRACE_PARAMETERS EnableParameters   // nullptr
    );
    if (EnableTraceEx2(session, &KERNEL_PROCESS,
                   EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                   TRACE_LEVEL_INFORMATION,
                   0, 0, 0, nullptr) != ERROR_SUCCESS) { 
                    fill_props(props);
                    ControlTraceW(session, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);
                    return 1; }

    // ③ 接消费者
    TRACEHANDLE trace = 0;
    // TODO ③
    EVENT_TRACE_LOGFILEW logfile = {};
    logfile.LoggerName          = (LPWSTR)SESSION_NAME;
    logfile.ProcessTraceMode    = PROCESS_TRACE_MODE_REAL_TIME
                                | PROCESS_TRACE_MODE_EVENT_RECORD;
    logfile.EventRecordCallback = on_event;

    trace = OpenTraceW(&logfile);

    // 起 stopper 线程（给了）
    HANDLE th = CreateThread(nullptr, 0, stopper, nullptr, 0, nullptr);

    // ④ 收事件
    // TODO ④
    ProcessTrace(&trace, 1, nullptr, nullptr);

    // ⑤ 收尾
    // TODO ⑤
    CloseTrace(trace);

    WaitForSingleObject(th, 6000);
    CloseHandle(th);

    return 0;
}
