#define NOMINMAX
#include <Windows.h>
#include <cstdio>

// 栈溢出：每递归一层就吃掉一块栈空间，直到把栈吃光。
// 和空指针的区别：这不是「访问了非法地址」，是「栈这个区域被写穿了」。

static int g_depth = 0;

static void recurse(int remaining) {
    if (remaining <= 0) return;
    // 每层 1KB 的局部数组。默认线程栈是 1MB，
    // 所以大约 1000 层左右就会撞到底。
    volatile char buf[1024];
    buf[0] = (char)(g_depth & 0x7F);      // 别让编译器把 buf 优化掉
    buf[1023] = buf[0];

    g_depth++;

    if ((g_depth % 200) == 0) {
        printf("深度 = %d\n", g_depth);
        fflush(stdout);
    }
    
    recurse(remaining - 1);                             // 没有终止条件
}

int main() {
    int n = 2000;                          // ← 先测 500

    printf("开始递归 %d 层\n", n);
    fflush(stdout);

    recurse(n);

    printf("正常结束，实际深度 = %d\n", g_depth);
    return 0;
}
