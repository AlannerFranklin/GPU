#define NOMINMAX
#include <Windows.h>
#include <cstdio>
#include "gpuinfo.h"

// ═══════════════════════════════════════════════════════════════
//  NVML 最小定义 —— 只抄我们要用的那几样
//  真头文件是 nvml.h（CUDA Toolkit 里有），这里不 include 它，
//  因为一旦 include 就会【静态链接】，那就违背今天的主题了
// ═══════════════════════════════════════════════════════════════

struct nvmlMemory_t {
    unsigned long long total;
    unsigned long long free;
    unsigned long long used;
};

static const int NVML_TEMPERATURE_GPU = 0;


using nvmlReturn_t = int;              // 0 = 成功，非 0 是错误码
using nvmlDevice_t = void*;            // 不透明的设备句柄

using nvmlDeviceGetHandleByIndex_v2_t = nvmlReturn_t(WINAPI*)(unsigned int, nvmlDevice_t*);
using nvmlDeviceGetName_t             = nvmlReturn_t(WINAPI*)(nvmlDevice_t, char*, unsigned int);
using nvmlDeviceGetTemperature_t      = nvmlReturn_t(WINAPI*)(nvmlDevice_t, int, unsigned int*);
using nvmlDeviceGetMemoryInfo_t       = nvmlReturn_t(WINAPI*)(nvmlDevice_t, nvmlMemory_t*);


static const nvmlReturn_t NVML_SUCCESS = 0;

using nvmlInit_v2_t           = nvmlReturn_t(WINAPI*)();
using nvmlShutdown_t          = nvmlReturn_t(WINAPI*)();
using nvmlDeviceGetCount_v2_t = nvmlReturn_t(WINAPI*)(unsigned int*);

bool print_gpu_info() {
    // ① 找库
    HMODULE h = LoadLibraryW(L"nvml.dll");

    HMODULE cu = LoadLibraryW(L"nvcuda.dll");
    if (cu) {
        auto cuInit = reinterpret_cast<int(WINAPI*)(unsigned int)>(GetProcAddress(cu, "cuInit"));
        printf("[nvcuda] loaded, cuInit = %p\n", (void*)cuInit);
        FreeLibrary(cu);
    } else {
        printf("[nvcuda] not found (no CUDA driver)\n");
    }
    if (h == nullptr) {
        DWORD e = GetLastError();
        if (e == 126) {
            printf("[nvml]   not found (no NVIDIA driver)\n");
            printf("[nvml]   GPU info unavailable, continuing without it\n");
        } else {
            printf("[nvml]   LoadLibrary failed: %lu\n", e);
        }
        return false;      // 降级，不是错误 —— 见 handover 的 return 0/1 判据
    }

    // ② 找函数
    auto init = reinterpret_cast<nvmlInit_v2_t>(GetProcAddress(h, "nvmlInit_v2"));
    auto shut = reinterpret_cast<nvmlShutdown_t>(GetProcAddress(h, "nvmlShutdown"));
    auto cnt  = reinterpret_cast<nvmlDeviceGetCount_v2_t>(GetProcAddress(h, "nvmlDeviceGetCount_v2"));

    // 在找函数那段，加三行
    auto getHandle = reinterpret_cast<nvmlDeviceGetHandleByIndex_v2_t>(GetProcAddress(h, "nvmlDeviceGetHandleByIndex_v2"));
    auto getName   = reinterpret_cast<nvmlDeviceGetName_t>(GetProcAddress(h, "nvmlDeviceGetName"));
    auto getTemp   = reinterpret_cast<nvmlDeviceGetTemperature_t>(GetProcAddress(h, "nvmlDeviceGetTemperature"));
    auto getMem    = reinterpret_cast<nvmlDeviceGetMemoryInfo_t>(GetProcAddress(h, "nvmlDeviceGetMemoryInfo"));

    if (!init || !shut || !cnt || !getHandle || !getName || !getTemp || !getMem) {
        printf("[nvml]   loaded but missing symbols (driver too old)\n");
        FreeLibrary(h);
        return false;
    }

    // ③ 初始化
    nvmlReturn_t r = init();
    if (r != NVML_SUCCESS) {
        printf("[nvml]   nvmlInit_v2 returned %d\n", r);
        FreeLibrary(h);
        return false;
    }

    // ④ 问有几块卡
    unsigned int n = 0;
    r = cnt(&n);
    if (r != NVML_SUCCESS) {
        printf("[nvml]   nvmlDeviceGetCount_v2 returned %d\n", r);
        shut();
        FreeLibrary(h);
        return false;
    }
    printf("[nvml]   %u NVIDIA GPU(s) found\n", n);

    for (unsigned int i = 0; i < n; i++) {
        nvmlDevice_t dev = nullptr;
        if (getHandle(i, &dev) != NVML_SUCCESS) continue;

        char name[96] = {0};
        getName(dev, name, sizeof(name));          // ← char*，不是 wchar_t*

        unsigned int temp = 0;
        getTemp(dev, NVML_TEMPERATURE_GPU, &temp);

        nvmlMemory_t mem = {};
        getMem(dev, &mem);

        printf("GPU %u: %s | %u C | mem %.1f / %.1f GB\n",
            i, name, temp,
            mem.used / 1073741824.0, mem.total / 1073741824.0);
    }

    // ⑤ 收尾：必须反着来
    shut();
    FreeLibrary(h);
    return true;
}
