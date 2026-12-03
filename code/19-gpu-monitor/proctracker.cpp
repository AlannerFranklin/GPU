#include "proctracker.h"
#include <evntrace.h>
#include <evntcons.h>
#include <tdh.h>
#include <vector>
#include <map>
#include <string>

// ═════════ 全局状态 ═════════
static std::map<DWORD, std::wstring> g_names;
static CRITICAL_SECTION  g_lock;
static bool              g_lock_ready = false;

static TRACEHANDLE       g_session = 0;
static TRACEHANDLE       g_trace   = INVALID_PROCESSTRACE_HANDLE;
static HANDLE            g_thread  = nullptr;

// 必须活到 CloseTrace —— 见 proctracker_start 里的注释
static EVENT_TRACE_LOGFILEW g_logfile = {};

static const wchar_t* SESSION_NAME = L"GpuMonitorProc";

static const int PROPS_BUFSIZE =
    sizeof(EVENT_TRACE_PROPERTIES) + 2 * MAX_PATH * sizeof(wchar_t);

static void fill_props(EVENT_TRACE_PROPERTIES* props) {
    ZeroMemory(props, PROPS_BUFSIZE);
    props->Wnode.BufferSize = PROPS_BUFSIZE;
    props->Wnode.Flags      = WNODE_FLAG_TRACED_GUID;
    props->LogFileMode      = EVENT_TRACE_REAL_TIME_MODE;     // 实时模式
    props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES); // 名字放在结构体后面
}

// 取事件负载里任意一个字段的原始字节。两段式：先问大小，再让它填。
std::vector<BYTE> get_prop(PEVENT_RECORD ev, const wchar_t* field) {

    // ① 告诉 TDH「我要问的是哪个字段」
    PROPERTY_DATA_DESCRIPTOR desc = {};
    desc.PropertyName = (ULONGLONG)(ULONG_PTR)field;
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

// 真正的逻辑。异常处理放在外层 on_event 里（__try 不能和析构对象共存）。
static void on_event_impl(PEVENT_RECORD ev) {
    USHORT id = ev->EventHeader.EventDescriptor.Id;
    if (id != 1 && id != 2) return;          // 1=ProcessStart  2=ProcessStop

    auto pidBuf = get_prop(ev, L"ProcessID");
    if (pidBuf.empty()) return;

    DWORD pid = *(DWORD*)pidBuf.data();

    std::wstring name;
    bool hasName = false;
    if (id == 1) {
        auto nameBuf = get_prop(ev, L"ImageName");
        if (!nameBuf.empty()) {
            // get_prop 只保证有 size 个字节，【不保证】以 L'\0' 结尾。
            // 不补的话，wcsrchr / wstring 会一路读到内存外面。
            nameBuf.push_back(0);
            nameBuf.push_back(0);          // wchar_t 是 2 字节，补两个 BYTE

            const wchar_t* path  = (const wchar_t*)nameBuf.data();
            const wchar_t* slash = wcsrchr(path, L'\\');
            name = slash ? slash + 1 : path;
            hasName = true;
        }
    }

    // 只有读写 map 进锁；上面的 get_prop 是慢活，必须放在锁外，
    // 否则 ETW 线程被主线程堵住 -> ProcessTrace 不取事件 -> 缓冲区积压丢事件。
    EnterCriticalSection(&g_lock);
    if (id == 1) {
        if (hasName) g_names[pid] = name;
    } else {
        g_names.erase(pid);                // 进程退出就删，否则 map 无限涨
    }
    LeaveCriticalSection(&g_lock);
}

// C++ 异常和 SEH 都不许穿过 C 回调的边界 —— 穿过去整个进程就没了。
void WINAPI on_event(PEVENT_RECORD ev) {
    __try {
        on_event_impl(ev);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // 丢一个事件，换个进程活着
    }
}

static DWORD WINAPI trace_thread(LPVOID) {
    ProcessTrace(&g_trace, 1, nullptr, nullptr);
    return 0;
}

bool proctracker_start() {

    InitializeCriticalSection(&g_lock);
    g_lock_ready = true;

    std::vector<BYTE> propsBuf(PROPS_BUFSIZE);
    auto* props = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(propsBuf.data());
    fill_props(props);

    // 清掉上次可能残留的会话
    ControlTraceW(0, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);

    fill_props(props);
    if (StartTraceW(&g_session, SESSION_NAME, props) != ERROR_SUCCESS) {
        return false;                      // 多半是没管理员权限（错误码 5）
    }

    static const GUID KERNEL_PROCESS =
        { 0x22FB2CD6, 0x0E7B, 0x422B, { 0xA0, 0xC7, 0x2F, 0xAD, 0x1F, 0xD0, 0xE7, 0x16 } };

    ULONG err = EnableTraceEx2(
        g_session,
        &KERNEL_PROCESS,
        EVENT_CONTROL_CODE_ENABLE_PROVIDER,
        TRACE_LEVEL_INFORMATION,
        0, 0, 0,
        nullptr
    );

    if (err != ERROR_SUCCESS) {
        fill_props(props);
        ControlTraceW(g_session, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);
        return false;                      // 会话已经起来了，必须先停
    }

    // ⚠ 这个结构体【必须活到 CloseTrace】——OpenTrace 记的是它的地址，
    //   ProcessTrace 在后台线程里会一直读它。写成局部变量的话，
    //   proctracker_start 一返回这块栈就被覆盖，ProcessTrace 踩到垃圾就会崩。
    g_logfile.LoggerName          = (LPWSTR)SESSION_NAME;
    g_logfile.ProcessTraceMode    = PROCESS_TRACE_MODE_REAL_TIME
                                  | PROCESS_TRACE_MODE_EVENT_RECORD;
    g_logfile.EventRecordCallback = on_event;

    g_trace = OpenTraceW(&g_logfile);
    if (g_trace == INVALID_PROCESSTRACE_HANDLE) {
        fill_props(props);
        ControlTraceW(g_session, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);
        return false;
    }

    g_thread = CreateThread(nullptr, 0, trace_thread, nullptr, 0, nullptr);
    if (g_thread == nullptr) {
        fill_props(props);
        ControlTraceW(g_session, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);
        CloseTrace(g_trace);
        return false;
    }

    return true;
}

void proctracker_stop() {
    if (g_thread == nullptr) return;

    std::vector<BYTE> propsBuf(PROPS_BUFSIZE);
    auto* props = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(propsBuf.data());
    fill_props(props);

    // 停会话 -> ProcessTrace 返回 -> 后台线程退出
    ControlTraceW(0, SESSION_NAME, props, EVENT_TRACE_CONTROL_STOP);

    WaitForSingleObject(g_thread, 5000);

    CloseTrace(g_trace);
    CloseHandle(g_thread);
    g_thread = nullptr;
}

std::wstring proctracker_name(DWORD pid) {
    if (!g_lock_ready) return L"";

    EnterCriticalSection(&g_lock);
    auto it = g_names.find(pid);
    std::wstring result = (it != g_names.end()) ? it->second : L"";
    LeaveCriticalSection(&g_lock);
    return result;
}

size_t proctracker_size() {
    if (!g_lock_ready) return 0;

    EnterCriticalSection(&g_lock);
    size_t n = g_names.size();
    LeaveCriticalSection(&g_lock);
    return n;
}
