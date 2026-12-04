// 指针声明自测器
//
// 用法：
//   ptr_quiz.exe        第 1 关（基础题，可反复刷）
//   ptr_quiz.exe 2      第 2 关（复核题，类型/形状/个数全换）
//
// 正确答案由编译器用 sizeof 现算，不是我手填的 —— 抄不了，也没法蒙。
//
// 只问两个数，第三个是推论：
//   ② sizeof(p)    ← 整个变量多大
//   ③ sizeof(*p)   ← 「一格」多大
//   ④ p+1 前进多少 = ③（这条规则永远成立）
//
// 刷到连续三遍全对，再用第 2 关验收。

#include <cstdio>
#include <cstdlib>

static int g_ok = 0;
static int g_total = 0;

template <typename P>
static void ask(const char* name, P& p) {
    // p 是引用，所以数组不会退化；sizeof(*p) 里 p 会退化，得到「一个元素」
    const size_t ans2 = sizeof(p);
    const size_t ans3 = sizeof(*p);

    printf("──── %s\n", name);
    printf("  ② sizeof(p)  = ?  ");
    unsigned long long a2 = 0;
    if (scanf_s("%llu", &a2) != 1) { printf("\n(输入结束)\n"); exit(0); }

    printf("  ③ sizeof(*p) = ?  ");
    unsigned long long a3 = 0;
    if (scanf_s("%llu", &a3) != 1) { printf("\n(输入结束)\n"); exit(0); }

    g_total += 2;
    if (a2 == ans2) { printf("  ② OK\n"); g_ok++; }
    else            { printf("  ② X  正确 = %zu\n", ans2); }

    if (a3 == ans3) { printf("  ③ OK      （④ p+1 = ③ = %zu）\n", ans3); g_ok++; }
    else            { printf("  ③ X  正确 = %zu\n", ans3); }

    printf("\n");
}

// ── 第 1 关：基础 ────────────────────────────────────────
static void set1() {
    short     s = 0;
    int       i = 0;
    double    d = 0;
    long long L = 0;
    char      c = 0;

    short*      pa[4] = { &s, &s, &s, &s };
    int*        pb[5] = { &i, &i, &i, &i, &i };
    double*     pc[3] = { &d, &d, &d };
    long long*  pd[2] = { &L, &L };
    char*       pe[6] = { &c, &c, &c, &c, &c, &c };

    ask("short     *p[4]", pa);
    ask("int       *p[5]", pb);
    ask("double    *q[3]", pc);
    ask("long long *p[2]", pd);
    ask("char      *p[6]", pe);

    short     sa[4] = {};
    int       ia[5] = {};
    double    da[3] = {};
    long long La[2] = {};
    char      ca[6] = {};

    short     (*ra)[4] = &sa;
    int       (*rb)[5] = &ia;
    double    (*rc)[3] = &da;
    long long (*rd)[2] = &La;
    char      (*re)[6] = &ca;

    ask("short     (*p)[4]", ra);
    ask("int       (*p)[5]", rb);
    ask("double    (*q)[3]", rc);
    ask("long long (*p)[2]", rd);
    ask("char      (*p)[6]", re);
}

// ── 第 2 关：复核（类型 / 形状 / 个数全换）──────────────
static void set2() {
    float         f  = 0;
    long          lo = 0;
    unsigned char uc = 0;
    bool          b  = false;

    // 数组：元素是指针
    float*         qa[7] = { &f,&f,&f,&f,&f,&f,&f };
    long*          qb[6] = { &lo,&lo,&lo,&lo,&lo,&lo };
    unsigned char* qc[9] = { &uc,&uc,&uc,&uc,&uc,&uc,&uc,&uc,&uc };
    bool*          qd[3] = { &b,&b,&b };

    ask("float         *p[7]", qa);
    ask("long          *p[6]", qb);
    ask("unsigned char *p[9]", qc);
    ask("bool          *p[3]", qd);

    // 指针：指向一整个数组
    float         fa[7]  = {};
    long          la[6]  = {};
    unsigned char uca[9] = {};
    bool          ba[3]  = {};

    float         (*ra)[7] = &fa;
    long          (*rb)[6] = &la;
    unsigned char (*rc)[9] = &uca;
    bool          (*rd)[3] = &ba;

    ask("float         (*p)[7]", ra);
    ask("long          (*p)[6]", rb);
    ask("unsigned char (*p)[9]", rc);
    ask("bool          (*p)[3]", rd);
}

int main(int argc, char** argv) {
    const int which = (argc > 1 && argv[1][0] == '2') ? 2 : 1;

    printf("=== 指针声明自测 · 第 %d 关 ===\n", which);
    printf("每题填 ② 和 ③，④ 自动等于 ③\n\n");

    if (which == 2) set2(); else set1();

    printf("=== 得分 %d / %d ===\n", g_ok, g_total);
    if (g_ok == g_total) printf("全对。\n");
    return g_ok == g_total ? 0 : 1;
}
