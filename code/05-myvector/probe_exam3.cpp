// 用非平凡类型（std::string 有析构函数）检验 reserve 里的释放方式
#include "myvector_exam3.h"
#include <string>
#include <cstdio>
#include <cstdlib>

#ifdef _MSC_VER
#include <crtdbg.h>
#endif

int main() {
#ifdef _MSC_VER
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

    {
        MyVector<std::string> v;
        for (int i = 0; i < 100; i++) {
            v.push_back(std::string(64, 'A') + std::to_string(i));
        }
        printf("size = %zu, capacity = %zu\n", v.size(), v.capacity());
        printf("v[0]  = %s\n", v[0].c_str());
        printf("v[99] = %s\n", v[99].c_str());
    }

    printf("--- 作用域结束，MyVector 已析构 ---\n");
    printf("如果下面出现 LEAK / Heap corruption，就是 delete 用错了\n");
    return 0;
}
