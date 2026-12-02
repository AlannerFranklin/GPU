# Windows 崩溃分析报告

> 五种典型崩溃的复现、定位与修复。源码在 `code/21-debug/`，全部可编译可复现。

## 环境

| 项 | 值 |
|---|---|
| OS | Windows 11 (build 26300) |
| 编译器 | MSVC 14.51 (Visual Studio 2026) |
| 调试器 | WinDbg 1.2611 |
| 构建 | CMake + Ninja，`/Zi /DEBUG`，**调试目标显式关优化 `/Od /Ob0`** |

**为什么必须关优化**：`/O2` 会把小函数内联，调用栈塌成一层（见第 1 节的对比）。

---

## 一、空指针解引用

### 复现

`crash_nullptr.cpp`：四层调用 `main → level1 → level2 → level3`，
指针在 `main` 里被置为 `nullptr`，一路传到底层，在 `level3` 解引用。

### 现象

```
ExceptionCode:  c0000005 (Access violation)
Attempt to write to address 0000000000000000
Parameter[0]: 0000000000000001      ← 1 = 写（0=读，8=执行）
Parameter[1]: 0000000000000000      ← 目标地址
```

### 关键发现：优化会毁掉调用栈

**优化构建（`/O2 /Ob2`）下 `!analyze -v` 的输出：**

```
STACK_TEXT:
(Inline Function) : crash_nullptr!level3+0x29
(Inline Function) : crash_nullptr!level2+0x37
(Inline Function) : crash_nullptr!level1+0x45
0000006f`9e0ffdc0 : crash_nullptr!main+0x57
...
FAILURE_BUCKET_ID: INVALID_POINTER_WRITE_c0000005_crash_nullptr.exe!main
FAULTING_SOURCE_LINE_NUMBER: 28          ← main 里的 level1(p);
```

四个 `static` 小函数被编译器整个内联进 `main`，**栈上只剩一帧**，
自动分析把崩溃归到 `main`，指向的是调用行而不是解引用行。

**关优化（`/Od /Ob0`）后：**

```
STACK_TEXT:
00  crash_nullptr!level3+0x33
01  crash_nullptr!level2+0x24
02  crash_nullptr!level1+0x24
03  crash_nullptr!main+0x28
...
FAILURE_BUCKET_ID: INVALID_POINTER_WRITE_c0000005_crash_nullptr.exe!level3
FAULTING_SOURCE_LINE_NUMBER: 11          ← *p = 42;
```

崩溃函数归到 `level3`，源码行精确到 `*p = 42;`。

### 手法汇编对比

| 构建 | 指令 |
|---|---|
| 优化 | `mov dword ptr [0],2Ah` ← 编译器编译期就知道 p 恒为 0，把变量消掉了 |
| 关优化 | `mov dword ptr [rax],2Ah` ← p 运行时装进 rax，恰为 0 |

编译器越聪明，你的错误被抹得越平，调用栈也越短。

### 根因与修复

**崩溃在 `level3`，错误在 `main`。** `main` 创建了 `nullptr` 并向下传递，
`level3` 只是第一个真正使用它的地方。

修复：`main` 里分配有效内存，或在每一层入口检查指针。

### 结论

> `!analyze -v` 给出的是**崩溃点**，永远不是**犯错点**。
> 从崩溃帧往调用栈上溯，找到「坏值是在哪一层被制造出来的」，才是根因。

---

## 二、栈溢出

### 复现

`crash_stackoverflow.cpp`：`recurse()` 每层分配 `volatile char buf[1024]`，
无终止条件。

### 现象

```
EXCEPTION_CODE: c00000fd            ← STATUS_STACK_OVERFLOW
FAILURE_BUCKET_ID: STACK_OVERFLOW_c00000fd_crash_stackoverflow.exe!recurse
```

**注意 `EXCEPTION_CODE` 后跟 `<Unable to get error code text>`** ——
WinDbg 未能翻译这个码，但 `FAILURE_BUCKET_ID` 已直接写明 `STACK_OVERFLOW`。
**两个信息源互补，这是读崩溃输出时的一条实用经验。**

### 用栈帧间隔反推深度

`kb` 输出中相邻帧的 `Child-SP` 差值恒定：

```
00  Child-SP = ...3c90
01  Child-SP = ...40d0     差 0x440
02  Child-SP = ...4510     差 0x440
```

`0x440 = 1088 字节` = `buf[1024]` + 约 64 字节帧开销。

默认线程栈 1 MB：

```
1,048,576 ÷ 1088 ≈ 964 层
```

实测在深度 800 与 1000 之间崩溃，与计算一致。

### 根因与修复

**本质是「递归深度 × 每层栈开销 > 栈容量」，而不是「递归写错了」。**

三种成因与对策：

| 成因 | 对策 |
|---|---|
| 终止条件写错或缺失 | 补条件 |
| 终止条件正确，但深度与输入规模成正比 | 改迭代（显式栈），或加大线程栈 |
| 每层占用过大（大局部数组） | 数据移入堆（`std::vector`），栈上只留指针 |

### 补上终止条件之后

给 `recurse` 加上 `if (remaining <= 0) return;`，用两个不同的 `n` 验证：

| n | 栈占用 | 实际结果 |
|---|---|---|
| 500 | 500 × 1088 = 544,000 | **正常结束，实际深度 500** |
| 2000 | 2000 × 1088 = 2,176,000 | **崩在深度 800~960 之间** |

安全上限可通过除法算出：

```
963 × 1088 = 1,047,744  <  1,048,576   能过
964 × 1088 = 1,048,832  >  1,048,576   崩
```

**同一个函数，终止条件正确，`n` 小能过、`n` 大照样崩。**

> **所以栈溢出不等于「递归写错了」，而是「递归深度 × 每层开销 > 栈容量」——
> 一个乘法问题，可以事先算出来。**

### 结论

> 栈溢出可以**计算出来**，不需要靠猜。
> 知道每层开销，就能预估任何递归函数的安全深度。
> 另外，栈溢出时调试器自身也可能展开不全——因为展开栈本身要消耗栈。

---

## 三、堆破坏

### 复现

`crash_heap.cpp`：`malloc(64)` 后写入第 65 个字节。

**必须用调试版 CRT（`/MDd`）**——Release 的 `_CrtCheckMemory` 是空实现，永远返回「没问题」。

CMake 配置：

```cmake
set_property(TARGET crash_heap PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDebugDLL")
target_compile_definitions(crash_heap PRIVATE _DEBUG)
```

### 现象

**越界写本身完全不报错：**

```
=== 第 65 个字节：越界写 ===
越界写完了。程序活得好好的。
因为【没人检查】—— 堆的边界不是硬件保护的。
```

**直到主动检查时才暴露：**

```
HEAP CORRUPTION DETECTED: after Normal block (#119) at 0x000001c9bfcba7f0.
CRT detected that the application wrote to memory after end of heap buffer.
Normal located at 0x000001c9bfcba7f0 is 64 bytes long.
```

### 定位

断在 `DebugBreak()` 后，`k` 显示出**栈上只有 `main`**：

```
00  KERNELBASE!wil::details::DebugBreak+0x2
01  crash_heap!main+0x1e9 [crash_heap.cpp @ 65]
02  crash_heap!invoke_main+0x39
...
```

**越界写那一行的栈痕迹已经完全消失。**

`.frame 1` + `dv` 取出局部变量：

```
block = 0x000001c9`bfcba7f0 "AAAAAAAA...AAAAAAAAAB???"
                              └── 64 个 A ──┘└ B ┘
```

`da` 验证：

```
000001c9`bfcba7f0  "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
000001c9`bfcba810  "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
000001c9`bfcba830  "B..............................."
```

`dc` 精确到字节：

```
000001c9`bfcba830  fdfdfd42 abababab abababab abababab  B...............
```

`fdfdfd42` 按小端序是 `42 fd fd fd`：

| 字节 | 值 | 含义 |
|---|---|---|
| block[64] | `0x42` = `'B'` | **越界写入的字节** |
| block[65..] | `0xFD` | 调试堆的 guard 区（no man's land） |

**`_CrtCheckMemory` 的工作原理就是：检查 guard 区是否仍然是全 `0xFD`。**

### 块头：`_CrtCheckMemory` 怎么知道这块是 64 字节

`dv` 给出 `block = 0x00000221347ab100`。往前 0x40 字节看：

```
00000221`347ab0c0  feeefeee feeefeee e6d79aa0 3c001d31  ............1..<
00000221`347ab0d0  347b1390 00000221 00000000 00000000  ..{4!...........
00000221`347ab0e0  00000000 00000000 00000000 00000001  ................
00000221`347ab0f0  00000040 00000000 00000043 fdfdfdfd  @.......C.......
                   └── 64 ──┘                  └前置guard┘
00000221`347ab100  41414141 41414141 41414141 41414141  AAAAAAAAAAAAAAAA
```

**相对 `block` 的偏移：**

| 偏移 | 内容 | 含义 |
|---|---|---|
| `-0x30` | `feeefeee` | 前一块已释放区域（Windows 堆的释放标记） |
| `-0x20` | 指针 | 块链表的上一块 / 下一块 |
| **`-0x10`** | **`0x00000040`** | **`nDataSize` = 64** |
| `-0x08` | `0x00000043` | 块类型 / 请求号 |
| `-0x04` | `fdfdfdfd` | **前置 guard（4 字节）** |
| `0` | `41414141` | 用户数据从这里开始 |
| `+0x40` | `42 fd fd fd` | **后置 guard，第 1 字节被 `0x42` 覆盖** |

**`_CrtCheckMemory` 的完整流程：**

1. 从 `block - 0x10` 读 `nDataSize` = 64
2. 计算后置 guard 位置 = `block + 64`
3. 检查该处 4 个字节是否仍为 `FD FD FD FD`
4. 实际读到 `42 FD FD FD` → 报告 `wrote to memory after end of heap buffer`
5. 报错文本中的 `is 64 bytes long` 即来自第 1 步读到的值

**这同时解释了 `free(p)` 为何不需要大小参数**：分配器在用户指针之前记账。
Windows 堆、glibc `malloc`、CUDA 显存分配器，都是这个设计——
**用户在中间用，分配器在两头记账。**

### 调试堆魔数表

内存窗口里出现这些值，可直接判断状态：

| 值 | 含义 |
|---|---|
| `0xFD` | no man's land（调试堆 guard 区） |
| `0xAB` | 已释放的 `malloc` 块 |
| `0xFEEEFEEE` | 已释放的 Windows 堆内存 |
| `0xCD` | 未初始化的 `new` 内存（Debug） |
| `0xDD` | 已释放的 `new` 内存（Debug） |
| `0xCC` | 未初始化栈 / `int 3` 指令填充 |

### 一个必须点出的陷阱

`!analyze -v` 报告：

```
FAULTING_SOURCE_LINE_NUMBER: 65
>   65:         DebugBreak();
```

**第 65 行是人工插入的断点，真正的 bug 在十几行之前的 `block[64] = 'B'`。**

### 结论

> 堆破坏**不留下犯罪现场**：栈上看不到，内存里只有「现在是 B」，没有「谁写的」。
> 调试器报告的源码行是**发现点**，不是**错误点**，两者在真实项目中可以相隔几百行、几个函数、甚至几个线程。

---

## 四、死锁

### 复现

`crash_deadlock.cpp`：两个线程各持一把 `CRITICAL_SECTION`，再互相请求对方的锁。

```
线程1: EnterCriticalSection(A) → Sleep → EnterCriticalSection(B)
线程2: EnterCriticalSection(B) → Sleep → EnterCriticalSection(A)
```

> ⚠️ **样例本身修过一次**：最早的 worker2 也写成先拿 A（和 worker1 同序），
> 两个线程只会在 A 上排队，**构不成循环等待，实测根本不死锁**（程序正常跑完并打印
> "不会到这里"）。改成 B → A 之后才复现。家机验证：`timeout 5` 退出码 **124**
> （被强杀）= 挂死；输出停在双方各说"要拿"对方那把锁。

### 现象

**程序不崩溃、不退出、不报错。**

运行输出停在：

```
[线程 2] 要拿 A
[线程 1] 要拿 B
（永远不动）
```

CPU 占用 0%，进程存活。**用户侧的表现是「卡住了」，没有任何错误信息。**

### 定位手法

**与前三种的根本区别：`g` 之后调试器不会自动获得控制权，必须手动 `Ctrl + Break` 中断。**

`~*k` 显示所有线程：

**7 个线程中只有 3 个属于被测程序**：

| 线程 | Call Site | 归属 |
|---|---|---|
| 0 | `crash_deadlock!main @ 60` | 本程序（在 `WaitForMultipleObjects`） |
| 1,2,3 | `ntdll!TppWorkerThread` | Windows 线程池，与本次问题无关 |
| **4** | **`crash_deadlock!worker1 @ 22`** | **本程序 ⚠** |
| **5** | **`crash_deadlock!worker2 @ 37`** | **本程序 ⚠** |
| 6 | `ntdll!DbgBreakPoint` | 调试器为中断创建的临时线程 |

> **读 `~*k` 的第一条纪律：先找带自己模块名的栈，其余跳过。**

两个卡住线程的栈结构完全一致：

```
00 ntdll!NtWaitForAlertByThreadId            ← 内核等待
01 ntdll!RtlpWaitOnCriticalSection           ← 等待临界区
02 ntdll!RtlpEnterCriticalSectionContended   ← Contended = 存在争用
03 ntdll!RtlEnterCriticalSection+0xf2        ← 公开 API
04 crash_deadlock!worker1+0x8e [@ 22]        ← 本程序的代码
```

**`Contended` 是关键：它说明不是首次尝试就获得，而是进入等待。**

### 死锁链

| 线程 | 行号 | 代码 | 在等 |
|---|---|---|---|
| `worker1` | 22 | `EnterCriticalSection(&g_lockB)` | B |
| `worker2` | 37 | `EnterCriticalSection(&g_lockA)` | A |

`main` 在 `WaitForMultipleObjects` 等这两个线程，因此也一并阻塞。

### 根因与修复

四个必要条件（互斥 / 持有并等待 / 不可剥夺 / 循环等待）同时满足。
实践中成本最低的是**破坏循环等待**。

**修复：统一加锁顺序。**

```cpp
// worker2 改为先 A 后 B，与 worker1 一致
EnterCriticalSection(&g_lockA);
Sleep(200);
EnterCriticalSection(&g_lockB);
```

**为什么有效**：两线程都先竞争 A，只有一个成功；失败者在 A 上等待时
**手上不持有任何锁**，不会阻塞成功者；成功者得以走完全程并释放 A。

循环等待链断裂。

### 结论

> 死锁是唯一「系统层面完全正常」的故障：进程在、线程在、内存正常、CPU 为 0。
> 没有任何「出错」的迹象，只有把线程栈逐个展开才能发现互相等待。
> 预防成本远低于排查成本——**全局约定一个加锁顺序**即可。

---

## 五、句柄泄漏

### 复现

`crash_handle_leak.cpp`：两段对照——

1. **RAII 版**：`Handle` 类析构时 `CloseHandle`，10000 次后句柄数不变
2. **泄漏版**：裸 `CreateEventW` 十万次，句柄存进全局 vector，从不 `CloseHandle`

### 现象

公司机（2026-12-01）：

```
开始时句柄数 = 78
已创建  50000 个，当前句柄数 = 50078
已创建 100000 个，当前句柄数 = 100078
结束时句柄数 = 100071
差值 = 100000 个句柄没有释放
```

家机复验（2026-12-02）：

```
开始时句柄数 = 63
[RAII 版] 创建 10000 个后，句柄数 = 63（应基本不变）
已创建  50000 个，当前句柄数 = 50063
已创建 100000 个，当前句柄数 = 100063
差值 = 100000 个句柄没有释放
```

**程序从头到尾没有报过一次错。** 输出正常、响应正常、退出正常。

> ⚠️ **样例本身修过一次**：最初这版用了 RAII 的 `Handle` 包裹句柄，析构时自动
> `CloseHandle`，结果"泄漏样例"实测 **0 泄漏**（69 → 69），代码和结论相反。
> 现在保留 RAII 作为**对照组**，另加裸句柄段作为**泄漏组**——差异一目了然。

### 危害范围

**句柄背后是内核对象，位于内核的共享池，不在进程内存里。**
泄漏消耗的是**全系统共用**的内核资源，因此受害的是其他进程，而不是自己。

用户侧现象：系统运行数天后，其他程序开始报「资源不足」。

### 定位手法

`!handle 0 0`（`0` = 所有句柄，`0` = 仅统计）：

**泄漏版本：**

```
Handle type    Count
Event          100012
File               12
Directory           8
...
```

**修复版本：**

```
36 Handles
Type             Count
None                 5
Event                6
File                 6
Directory            2
Mutant               1
Semaphore            2
Key                  3
IoCompletion         2
TpWorkerFactory      2
ALPC Port            1
WaitCompletionPacket 6
```

| 项 | 泄漏版 | 修复版 |
|---|---|---|
| 总句柄数 | **100,071** | **36** |
| `Event` | **100,012** | **6** |

> **判据不是「有多少」，而是「涨不涨」。**
> 一个空的控制台程序天然占用 30 个左右句柄，这是正常的。

### 修复：RAII

```cpp
class Handle {
public:
    explicit Handle(HANDLE h) : h_(h) {}
    ~Handle() {
        if (h_ != nullptr && h_ != INVALID_HANDLE_VALUE) {
            CloseHandle(h_);
        }
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    HANDLE get() const { return h_; }
private:
    HANDLE h_;
};
```

**RAII 相比手写 `CloseHandle` 的实质优势：不论从哪条路径离开作用域
（正常返回、`break`、提前 `return`、抛异常），析构函数一定执行。**

### 结论

> 句柄泄漏最难查：它不崩溃、不卡顿、不报错，只是悄悄消耗全局内核资源。
> 唯一的早期信号是**长时间运行进程的句柄数单调上升**。
> 凡「成对的操作」（创建/销毁、打开/关闭、加锁/解锁），都应封装进对象，
> 由析构函数负责释放。

---

## 附：方法论

### 四步读崩溃

```
第 1 步  !analyze -v           → Failure.Bucket 给出崩溃函数
第 2 步  k / kb                → 从 00 向上读「谁调用了谁」
第 3 步  FAULTING_SOURCE_LINE  → 精确到源码行
第 4 步  上溯                → 坏值是在哪一层被制造的
```

**第 4 步才是根因。前 3 步只描述现场。**

### 命令速查

| 命令 | 用途 |
|---|---|
| `!analyze -v` | 自动分析，给出 Failure.Bucket |
| `k` / `kb` / `kb N` | 调用栈，`N` 限制层数 |
| `~*k` | 所有线程的调用栈 |
| `.frame N` | 切换到第 N 帧 |
| `dv` | 当前帧的局部变量（含内存内容） |
| `da <addr>` | 按 ASCII 显示内存 |
| `dc <addr> L N` | 按 4 字节显示 N 个值 |
| `!handle 0 0` | 进程所有句柄按类型统计 |
| `Ctrl + Break` | 中止一个不崩溃、不退出的调试对象 |

### 异常码

| 码 | 名称 | 出处 |
|---|---|---|
| `0xC0000005` | ACCESS_VIOLATION | 空指针、野指针、越界 |
| `0xC00000FD` | STACK_OVERFLOW | 栈溢出 |
| `0xC0000374` | HEAP_CORRUPTION | 堆破坏（Windows 堆） |
| `0x80000003` | BREAKPOINT | `int 3` / `DebugBreak()` |

`0xC0000005` 的 `Parameter[0]`：`0` = 读，`1` = 写，`8` = 执行。

### 两个环境层面的坑

**1. 构建成功不等于运行的是新代码。**
构建脚本 `if errorlevel 1` 只检查 `>= 1`，而 CMake 失败时返回 `-1`，
脚本会照样打印 `[OK] Build succeeded`。已改为 `if not "%errorlevel%"=="0"`。

**2. 调试器会锁住被调试的 exe。**
程序停在断点时，链接器报 `LNK1104: 无法打开文件 xxx.exe`。
**必须先在调试器中退出（`q`）或杀掉调试对象，再重新构建。**

### 地址不可跨运行复用

Windows 启用 ASLR，每次运行的模块基址与堆地址都不同。
**任何地址只能从当前这次调试中读取，不能从他人的输出中抄录。**
