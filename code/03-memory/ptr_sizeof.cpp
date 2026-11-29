// 三兄弟实验：sizeof + 地址步长，让编译器给出答案
// 用法：cl /nologo /EHsc /utf-8 ptr_sizeof.cpp /Fe:ptr_sizeof.exe && .\ptr_sizeof.exe
#include <cstdio>

int main() {
    int**       p1 = nullptr;
    int (*p2)[5]    = nullptr;
    int *p3[5]      = {};

    printf("=== sizeof ===\n");
    printf("p1  int**      : sizeof(p)=%zu  sizeof(*p)=%zu  sizeof(**p)=%zu\n",
           sizeof(p1), sizeof(*p1), sizeof(**p1));
    printf("p2  int(*)[5]  : sizeof(p)=%zu  sizeof(*p)=%zu  sizeof(**p)=%zu\n",
           sizeof(p2), sizeof(*p2), sizeof(**p2));
    printf("p3  int*[5]    : sizeof(p)=%zu  sizeof(*p)=%zu  sizeof(**p)=%zu\n",
           sizeof(p3), sizeof(*p3), sizeof(**p3));

    printf("\n=== p + 1 前进多少字节（用真实数组，避免空指针运算）===\n");

    int  a = 42;
    int* pa = &a;
    int** pp = &pa;
    printf("p1  int**      : p+1 前进 %td 字节\n",
           (char*)(pp + 1) - (char*)pp);

    int  arr[5] = {1, 2, 3, 4, 5};
    int (*p2r)[5] = &arr;
    printf("p2  int(*)[5]  : p+1 前进 %td 字节（正好跳过一行 int[5]）\n",
           (char*)(p2r + 1) - (char*)p2r);

    int* p3r[5] = {&a, &a, &a, &a, &a};
    // ⚠️ 数组名在表达式里会【退化成指向首元素的指针】：int*[5] → int**
    //    所以 p3r + 1 走一个 int*（8 字节），不是 40。
    //    要跳整个数组，必须取数组的地址：&p3r + 1（类型是 int*(*)[5]）
    printf("p3  int*[5]    : p+1    前进 %td 字节（退化后按 int* 走）\n",
           (char*)(p3r + 1) - (char*)p3r);
    printf("               : &p+1   前进 %td 字节（取整个数组的地址才跳 40）\n",
           (char*)(&p3r + 1) - (char*)&p3r);

    printf("\n=== 类型名（编译器怎么念）===\n");
    printf("p2 的元素类型是 int[5]，所以 *p2 是数组，sizeof=20\n");
    printf("p3 的元素类型是 int*，所以 *p3 是指针，sizeof=8\n");

    // ⚠️ 用 char（1 字节）排除"数值碰巧相等"的干扰：
    //    int/double/long long 都是 4 或 8 字节，容易让错误的推导也算对数字
    printf("\n=== 无巧合版：char（1 字节）===\n");
    char (*d)[7] = nullptr;     // 一个指针，指向 char[7]
    char *e[7]   = {};          // 一个数组，7 个 char*
    printf("char (*d)[7] : sizeof(d)=%zu  sizeof(*d)=%zu  sizeof(**d)=%zu\n",
           sizeof(d), sizeof(*d), sizeof(**d));
    printf("char *e[7]   : sizeof(e)=%zu  sizeof(*e)=%zu  sizeof(**e)=%zu\n",
           sizeof(e), sizeof(*e), sizeof(**e));

    char buf[7] = {};
    char (*dr)[7] = &buf;
    char* er[7] = {};
    printf("d + 1 前进 %td 字节（跳过 char[7]）\n", (char*)(dr + 1) - (char*)dr);
    printf("e + 1 前进 %td 字节（退化后按 char* 走）\n", (char*)(er + 1) - (char*)er);
    printf("&e + 1 前进 %td 字节（整个数组）\n", (char*)(&er + 1) - (char*)&er);

    // ============ 学员易错点专项：short / double ============
    printf("\n=== 专项：元素是指针还是值？===\n");
    short (*v)[4] = nullptr;
    short *w[4]   = {};
    double (*x)[2] = nullptr;

    printf("short (*v)[4] : sizeof(v)=%zu  sizeof(*v)=%zu  sizeof(**v)=%zu\n",
           sizeof(v), sizeof(*v), sizeof(**v));
    printf("short *w[4]   : sizeof(w)=%zu  sizeof(*w)=%zu  sizeof(**w)=%zu\n",
           sizeof(w), sizeof(*w), sizeof(**w));
    printf("double (*x)[2]: sizeof(x)=%zu  sizeof(*x)=%zu  sizeof(**x)=%zu\n",
           sizeof(x), sizeof(*x), sizeof(**x));

    printf("\n关键：w[0] 是一个 short*（指针，8 字节），不是 short（2 字节）\n");
    printf("      所以 sizeof(w) = 4 × 8 = 32，不是 4 × 2 = 8\n");

    return 0;
}
