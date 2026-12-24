#include "reduction_common.h"

constexpr int K = 4;

__global__ void reduction_exam7(float* a, float* out, int N) {
    __shared__ float tile[256];

    int base = blockIdx.x * (blockDim.x * K);

    float sum = 0.0;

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
        for (int offset = 16;offset >= 1;offset /= 2) {
            warp += __shfl_down_sync(0xffffffff, warp, offset);
        }
        if (threadIdx.x == 0) out[blockIdx.x] = warp;
    }
    

}

int main(int argc, char** argv) {
    int N = argc > 1 ? atoi(argv[1]) : 1024;
    int BLOCK = 256;
    run_benchmark(reduction_exam7, dim3(BLOCK), dim3(N / (K * BLOCK)), N);
}