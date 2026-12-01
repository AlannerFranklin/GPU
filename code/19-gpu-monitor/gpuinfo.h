#pragma once

// 探测本机 NVIDIA GPU 并打印型号 / 温度 / 显存。
//
// 返回 true  = 读到了至少一块 GPU
// 返回 false = 本机没有 nvml.dll，或驱动太老 —— 调用方应当降级继续
//
// 实现见 gpuinfo.cpp。这里只有【声明】，没有函数体。
bool print_gpu_info();
