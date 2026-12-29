#include "matmul_common.h"

__global__ void matmul_exam8(float* a, float* b, float* c, int N) {
    __shared__ float As[32][32];
    __shared__ float Bs[32][32];

    int row = blockDim.y * blockIdx.y + threadIdx.y;
    int col = blockDim.x * blockIdx.x + threadIdx.x;

    float sum = 0.0;

    for (int t = 0;t < N / 32;t++) {
        As[threadIdx.y][threadIdx.x] = a[(blockIdx.y * 32 + threadIdx.y) * N + t * 32 + threadIdx.x];
        Bs[threadIdx.y][threadIdx.x] = b[(t * 32 + threadIdx.y) * N + blockIdx.x * 32 + threadIdx.x];
    
        __syncthreads();

        for (int k = 0;k < 32;k++) {
            sum += As[threadIdx.y][k] * Bs[k][threadIdx.x];
        }
        __syncthreads();
    }
    c[row * N + col] = sum;
}

int main(int argc, char** argv) {
    int N = argc > 1 ? atoi(argv[1]) : 4096;
    run_benchmark(matmul_exam8, dim3(32, 32), dim3(N / 32, N / 32), N);
    return 0;
}
