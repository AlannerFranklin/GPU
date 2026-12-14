#include "reduction_common.h"

constexpr int K = 4;

__global__ void reduction_exam4(float* a, float *out, int N) {
    __shared__ float tile[256];

    int base = blockIdx.x * (blockDim.x * K);

    float sum = 0.0;

    for (int i = 0;i < K;i++) {
        sum += a[base + threadIdx.x + blockDim.x * i];
    }
    tile[threadIdx.x] = sum;

    __syncthreads();

    for (int i = blockDim.x / 2;i >= 32;i /= 2) {
        if (threadIdx.x < i) {
            tile[threadIdx.x] += tile[i + threadIdx.x];
        }
        __syncthreads();
    }

    if (threadIdx.x < 32) {
        float warp = tile[threadIdx.x];
        for (int off = 16;off >= 1;off /= 2) {
            warp += __shfl_down_sync(0xffffffff, warp, off);
        }
        if (threadIdx.x == 0) out[blockIdx.x] = warp;
    }
}

int main(int argc, char** argv) {
    int N = argc > 1 ? atoi(argv[1]) : 1024;
    const int BLOCK = 256;
    run_benchmark(reduction_exam4, dim3(BLOCK), dim3(N / (BLOCK * K)), N);
    return 0;
}