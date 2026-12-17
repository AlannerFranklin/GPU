#include "scan_common.h"

constexpr int TILE = 256;

__global__ void scan_exam2(float* a, float* out, int N) {
    __shared__ float tile[TILE];
    tile[threadIdx.x] = a[blockIdx.x * TILE + threadIdx.x];
    __syncthreads();

    for (int d = 1;d <= TILE / 2;d *= 2) {
        int right = threadIdx.x * d * 2 + d * 2 - 1;
        if (right < TILE) {
            tile[right] += tile[right - d];
        }
        __syncthreads();
    }
    tile[TILE - 1] = 0;
    __syncthreads();

    for (int d = TILE / 2;d >= 1;d /= 2) {
        int right = threadIdx.x * d * 2 + d * 2 - 1;
        if (right < TILE) {
            int left = right - d;
            float t = tile[left];
            tile[left] = tile[right];
            tile[right] = t + tile[right]; 
        }
        __syncthreads();
    }

    out[blockIdx.x * TILE + threadIdx.x] = tile[threadIdx.x];
}

int main(int argc, char** argv) {
    int N = argc > 1 ? atoi(argv[1]) : 1024;
    run_benchmark(scan_exam2, dim3(TILE), dim3(N / TILE), N);
    return 0;
}