#include "scan_common.h"

constexpr int TILE = 256;

__global__ void scan_exam5(float* a, float* out, int N) {
    __shared__ float tile[TILE];

    int base = blockIdx.x * TILE + threadIdx.x;

    tile[threadIdx.x] = a[base];

    __syncthreads();

    for (int d = 1;d <= TILE / 2;d *= 2) {
        int right = threadIdx.x * d * 2 + d * 2 - 1;
        if (right < TILE) {
            int left = right - d;
            tile[right] += tile[left];
        }
        __syncthreads();
    }

    tile[TILE - 1] = 0;
    __syncthreads();

    for (int d = blockDim.x / 2;d >= 1;d /= 2) {
        int right = threadIdx.x * d * 2 + d * 2 - 1;
        if (right < TILE) {
            int left = right - d;
            float t = tile[left];
            tile[left] = tile[right];
            tile[right] = tile[right] + t;
        }
        __syncthreads();
    }

    out[blockIdx.x * TILE + threadIdx.x] = tile[threadIdx.x];
}

int main(int argc, char** argv) {
    int N = argc > 1 ? atoi(argv[1]) : 1024;
    int BLOCK = 256;
    run_benchmark(scan_exam5, dim3(BLOCK), dim3(N / BLOCK), N);
}