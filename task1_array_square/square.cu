#include "square.h"
#include <cuda_runtime.h>

// 每个线程负责一个数组元素：y[i] = x[i] * x[i]
// 用 idx < N 做边界判断，保证 N 不是 blockSize 整数倍时尾部元素也被处理
__global__ void squareKernel(const float* x, float* y, int N) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < N) {
        y[idx] = x[idx] * x[idx];
    }
}

// 供主机代码调用：N 个元素 / 每块 256 线程，向上取整得到块数
void squareLaunch(const float* d_x, float* d_y, int N) {
    const int blockSize = 256;
    const int gridSize = (N + blockSize - 1) / blockSize;
    squareKernel<<<gridSize, blockSize>>>(d_x, d_y, N);
}
