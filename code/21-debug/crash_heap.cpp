#define NOMINMAX
#include <Windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <crtdbg.h>

// 堆破坏：写越界，但【不会立刻崩】——这是它最阴的地方。
//
// 堆只在你主动检查、或者分配/释放时偶发检查。所以：
//   犯错的地方（越界写）和 被发现的地方（_CrtCheckMemory / free）
//   中间可以隔几百行代码，甚至隔几个小时。
//
// 注意：这一条只有【调试版 CRT】的堆才有 guard 字节。
// Release 版 CRT 的 _CrtCheckMemory 是空实现，永远返回"没问题"。

int main() {
    // 让 CRT 的报告走标准输出，而不是弹一个没人点的对话框
    _CrtSetReportMode(_CRT_WARN,   _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN,   _CRTDBG_FILE_STDOUT);
    _CrtSetReportMode(_CRT_ERROR,  _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR,  _CRTDBG_FILE_STDOUT);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDOUT);

    // 只用调试堆，不在每次分配时全堆扫描（那样会巨慢）
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF);

    printf("=== 分配 64 字节 ===\n");
    printf("fflush 走起\n");
    fflush(stdout);

    char* block = (char*)malloc(64);
    if (block == nullptr) return 1;

    printf("block = %p\n", (void*)block);
    fflush(stdout);

    printf("=== 合法写满 64 字节 ===\n");
    fflush(stdout);
    memset(block, 'A', 64);

    printf("=== 第 65 个字节：越界写 ===\n");
    fflush(stdout);
    block[64] = 'B';                   // ← 真正的错误在这里

    printf("越界写完了。程序活得好好的。\n");
    printf("因为【没人检查】—— 堆的边界不是硬件保护的。\n");
    fflush(stdout);

    printf("=== 现在主动检查堆 ===\n");
    fflush(stdout);

    if (_CrtCheckMemory()) {
        printf(">>> _CrtCheckMemory 说：没问题 <<<\n");
        fflush(stdout);
    } else {
        printf(">>> _CrtCheckMemory 说：堆已被破坏 <<<\n");
        fflush(stdout);

        // DebugBreak() 就是插一条 int 3 指令。
        // 有调试器时 = 暂停，把控制权交给调试器；
        // 没调试器时 = 进程直接死掉（0x80000003）。
        // 用它可以把「发现问题的时刻」变成「可以看现场的断点」。
        DebugBreak();
    }

    printf("=== free ===\n");
    fflush(stdout);
    free(block);

    printf("=== 结束 ===\n");
    fflush(stdout);
    return 0;
}
