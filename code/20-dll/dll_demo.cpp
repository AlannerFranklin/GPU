#define NOMINMAX
#include <Windows.h>
#include <cstdio>

// ═══════════════════════════════════════════════════════════════
//  这两个是你的「旋钮」—— 后面的实验就是改这两行
// ═══════════════════════════════════════════════════════════════


// 要加载的 DLL。先拿 kernel32 试，它一定在
//static const wchar_t* DLL_NAME  = L"kernel32.dll";
//static const wchar_t* DLL_NAME = L"nvml.dll";
static const wchar_t* DLL_NAME = L"user32.dll";


// 要取的函数名。注意：GetProcAddress 要【窄字符】，这里不能加 L
//static const char*    FUNC_NAME = "GetTickCountX";
//static const char*    FUNC_NAME = "GetTickCountX";
static const char* PUNC_NAME = "MessageBoxW";

// 函数原型：告诉编译器「这个地址指向什么形状的函数」
// 形状不对 = 调用时栈崩
//using TickFn = DWORD(WINAPI*)();
using MsgBoxFn= int(WINAPI*)(HWND, LPCWSTR, LPCWSTR, UINT);




int main() {
    // ① 把 DLL 装进本进程
    HMODULE h = LoadLibraryW(DLL_NAME);
    if (h == nullptr) {
        printf("LoadLibrary(%ls) failed: %lu\n", DLL_NAME, GetLastError());
        return 1;                       // 失败就退出，没别的办法
    }
    printf("LoadLibrary ok, HMODULE = %p\n", (void*)h);

    // ② 在 DLL 里按名字找函数
    //FARPROC p = GetProcAddress(h, FUNC_NAME);
    FARPROC p = GetProcAddress(h, PUNC_NAME);
    if (p == nullptr) {
        //printf("GetProcAddress(%s) failed: %lu\n", FUNC_NAME, GetLastError());
        printf("GetProcAddress(%s) failed: %lu\n", PUNC_NAME, GetLastError());
        FreeLibrary(h);                 // ← 已经拿到了 DLL，必须先卸再退出
        return 1;
    }
    printf("GetProcAddress ok, address = %p\n", (void*)p);

    // ③ 把那个地址当成函数来调
    //TickFn fn = reinterpret_cast<TickFn>(p);
    MsgBoxFn fn = reinterpret_cast<MsgBoxFn>(p);
    fn(nullptr, L"这行字是 user32.dll 里的代码显示的", L"动态加载", MB_OK);
    //printf("%s() = %lu\n", FUNC_NAME, fn());

    // ④ 卸掉
    FreeLibrary(h);
    return 0;
}
