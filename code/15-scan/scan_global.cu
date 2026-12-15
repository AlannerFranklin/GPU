#include "scan_common.h"

constexpr int TILE = 256;

__global__ void scan_local(float* a, float* out, float* block_sums, int N) {
    __shared__ float tile[TILE];

    tile[threadIdx.x] = a[blockIdx.x * TILE + threadIdx.x];
    __syncthreads();

    for (int d = 1;d <= TILE / 2;d *= 2) {
        int right = threadIdx.x * 2 * d + 2 * d - 1;
        if (right < TILE) tile[right] += tile[right - d];
        __syncthreads();
    }
    if (threadIdx.x == 0) block_sums[blockIdx.x] = tile[TILE - 1];
    __syncthreads();

    tile[TILE - 1] = 0;
    __syncthreads();
    for (int d = TILE / 2;d >= 1;d /= 2) {
        int right = threadIdx.x * 2 * d + 2 * d - 1;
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

__global__ void scan_offsets(float* block_sums, int nBlocks) {
    __shared__ float tile[1024];
    tile[threadIdx.x] = block_sums[blockIdx.x * nBlocks + threadIdx.x];

}

__global__ void scan_add(float* out, float* block_sums, int elemsPerBlock) {
    int base = blockIdx.x * elemsPerBlock;
    float delta = block_sums[blockIdx.x];

    for (int i = threadIdx.x;i < elemsPerBlock;i += blockDim.x) out[base +i] += delta;
}

int main(int argc, char** argv) {
    int N = argc > 1 ? atoi(argv[1]) : 262144;
    int nBlocks = N / TILE;
    if (N % TILE != 0 || nBlocks > 1024) { printf("N must be multiple of TILE and N/TILE <= 1024\n"); return 1; }
}