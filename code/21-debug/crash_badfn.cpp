#define NOMINMAX
#include <Windows.h>
#include <cstdio>
#include <cstdint>

// 第五种之外的另一种：**调用一个非法的函数指针**
//
// 和之前几种的区别：
//   crash_nullptr   → 往空地址【写】
//   crash_badfn     → 跳到非法地址【执行】  ← 异常记录的 Parameter[0] 会是 8
//
// 仍然做三层调用，让调用栈有内容。

typedef void (*Fn)();

static void call_it(Fn f) {
    printf("call_it: 准备调用 %p\n", (void*)f);
    fflush(stdout);
    f();                       // ← 崩在这一行
}

static void outer(Fn f) {
    printf("outer: 收到函数指针 %p\n", (void*)f);
    call_it(f);
}

int main() {
    Fn f = (Fn)(uintptr_t)0x1234;      // ← 错误在这里制造
    printf("main: f = %p\n", (void*)f);
    outer(f);
    printf("main: 正常结束\n");
    return 0;
}
