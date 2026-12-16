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
    tile[threadIdx.x] = block_sums[threadIdx.x];
    __syncthreads();
    for (int d = 1;d <= nBlocks / 2;d *= 2) {
        int right = threadIdx.x * 2 * d + d * 2 - 1;
        if (right < nBlocks) tile[right] += tile[right - d];
        __syncthreads();
    }

    tile[nBlocks - 1] = 0;
    __syncthreads();
    for (int d = nBlocks / 2;d >= 1;d /= 2) {
        int right = threadIdx.x * 2 * d + 2 * d - 1;
        if (right < nBlocks) {
            int left = right - d;
            float t = tile[left];
            tile[left] = tile[right];
            tile[right] = t + tile[right];
        }
        __syncthreads();
    }
    block_sums[threadIdx.x] = tile[threadIdx.x];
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

    float* a_h = new float[N];
    float* out_h = new float[N];
    for (int i = 0;i < N;i++) a_h[i] = float(i % 7) - 3.0f;

    float *a_d = nullptr, *out_d = nullptr, *block_sums_d = nullptr;
    CUDA_CHECK(cudaMalloc((void**)&a_d, N * sizeof(float)));
    CUDA_CHECK(cudaMalloc((void**)&out_d, N * sizeof(float)));
    CUDA_CHECK(cudaMalloc((void**)&block_sums_d, nBlocks * sizeof(float)));

    CUDA_CHECK(cudaMemcpy(a_d, a_h, N * sizeof(float), cudaMemcpyHostToDevice));

    cudaEvent_t start, stop;
    CUDA_CHECK(cudaEventCreate(&start));
    CUDA_CHECK(cudaEventCreate(&stop));

    float min_time = 1e12f, ms = 0;
    for (int rep = 0; rep < 4; rep++) {
        if (rep == 0) {
            scan_local  <<<nBlocks, TILE>>>(a_d, out_d, block_sums_d, N);
            scan_offsets<<<1, nBlocks>>>   (block_sums_d, nBlocks);
            scan_add    <<<nBlocks, TILE>>> (out_d, block_sums_d, TILE);
        } else {
            cudaEventRecord(start);
            scan_local  <<<nBlocks, TILE>>>(a_d, out_d, block_sums_d, N);
            scan_offsets<<<1, nBlocks>>>   (block_sums_d, nBlocks);
            scan_add    <<<nBlocks, TILE>>> (out_d, block_sums_d, TILE);
            cudaEventRecord(stop);
            cudaGetLastError();
            cudaEventSynchronize(stop);
            cudaEventElapsedTime(&ms, start, stop);
            min_time = std::min(min_time, ms);
        }
    }
    printf("min_ms=%.6f\n", min_time);

    CUDA_CHECK(cudaMemcpy(out_h, out_d, N * sizeof(float), cudaMemcpyDeviceToHost));

    float run = 0.0f;
    int bad = 0;
    for (int i = 0; i < N; i++) {
        float expect = run;
        run += a_h[i];
        if (fabsf(out_h[i] - expect) > 1e-3f * (1.0f + fabsf(expect))) bad++;
    }
    printf(bad == 0 ? "OK\n" : "FAILED (bad=%d)\n", bad);

    delete[] a_h; delete[] out_h;
    cudaFree(a_d); cudaFree(out_d); cudaFree(block_sums_d);
    cudaEventDestroy(start); cudaEventDestroy(stop);
    return 0;
}