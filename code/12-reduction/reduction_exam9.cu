#include "reduction_common.h"

constexpr int K = 4;
__global__ void reduction_exam9(float* a, float* out, int N) {
    __shared__ float tile[256];
    float sum = 0.0;
    int base = blockDim.x * (blockIdx.x * K);
    for (int k = 0;k < K;k++) {
        sum += a[base + k * blockDim.x + threadIdx.x];
    }
    tile[threadIdx.x] = sum;
    __syncthreads();

    for (int s = blockDim.x / 2;s >= 32;s /= 2) {
        if (threadIdx.x < s) {
            tile[threadIdx.x] += tile[threadIdx.x + s];
        }
        __syncthreads();
    }

    if (threadIdx.x < 32) {
        float warp = tile[threadIdx.x];
        for (int offsets = 16;offsets >= 1;offsets /= 2) {
            warp += __shfl_down_sync(0xffffffff, warp, offsets);
        }
        if (threadIdx.x == 0) out[blockIdx.x] = warp;
    }
}

int main(int argc, char** argv) {
    int N = argc > 1 ? atoi(argv[1]) : 4096;
    int BLOCK = 256;
    run_benchmark(reduction_exam9, dim3(BLOCK), dim3(N / (BLOCK * K)), N);
    return 0;
}