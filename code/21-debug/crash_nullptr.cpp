#define NOMINMAX
#include <Windows.h>
#include <cstdio>

// 故意做四层调用，让调用栈有内容可看。
// 崩溃点在 level3，但【犯错的】是 main —— 这两个不是同一个地方。

static void level3(int* p) {
    printf("level3: 准备往 %p 写入 42\n", (void*)p);
    fflush(stdout);
    *p = 42;                       // ← 崩在这一行
    printf("level3: 写完了（永远不会执行到这里）\n");
}

static void level2(int* p) {
    printf("level2: 收到指针 %p\n", (void*)p);
    level3(p);
}

static void level1(int* p) {
    printf("level1: 收到指针 %p\n", (void*)p);
    level2(p);
}

int main() {
    int* p = nullptr;              // ← 错误在这里制造
    printf("main: p = %p\n", (void*)p);
    level1(p);                     // ← 从这里开始传下去
    printf("main: 正常结束\n");
    return 0;
}
