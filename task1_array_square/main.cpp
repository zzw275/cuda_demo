#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <chrono>
#include <cuda_runtime.h>
#include "square.h"

// 错误检查宏
#define CUDA_CHECK(call)                                                      \
    do {                                                                       \
        cudaError_t err = call;                                                \
        if (err != cudaSuccess) {                                              \
            fprintf(stderr, "CUDA error at %s:%d - %s\n",                     \
                    __FILE__, __LINE__, cudaGetErrorString(err));              \
            exit(EXIT_FAILURE);                                                \
        }                                                                      \
    } while (0)

// CPU 串行实现：y[i] = x[i] * x[i]
void squareCPU(const float* x, float* y, int N) {
    for (int i = 0; i < N; i++) {
        y[i] = x[i] * x[i];
    }
}

// 单个数组长度的测试记录
struct BenchResult {
    int N;
    double cpu_ms;
    double kernel_ms;
    double total_ms;
    bool pass;
};

int main() {
    // 覆盖 1K ~ 10M 五个数量级
    const int sizes[] = {1024, 10240, 102400, 1048576, 10485760};
    const int sizeCount = (int)(sizeof(sizes) / sizeof(sizes[0]));
    BenchResult results[8];

    cudaDeviceProp prop;
    CUDA_CHECK(cudaGetDeviceProperties(&prop, 0));
    printf("GPU: %s\n", prop.name);
    printf("y[i] = x[i] * x[i], block size = 256 threads\n\n");

    bool allPass = true;

    for (int s = 0; s < sizeCount; s++) {
        const int N = sizes[s];
        const size_t bytes = (size_t)N * sizeof(float);

        // ========== 主机内存与初始化 ==========
        float* h_x = (float*)malloc(bytes);
        float* h_cpu = (float*)malloc(bytes);
        float* h_gpu = (float*)malloc(bytes);
        if (h_x == NULL || h_cpu == NULL || h_gpu == NULL) {
            fprintf(stderr, "Host malloc failed for N = %d\n", N);
            return EXIT_FAILURE;
        }
        for (int i = 0; i < N; i++) {
            h_x[i] = 2.0f * sinf(i * 0.001f);  // 值域约 [-2, 2]
        }

        // ========== CPU 计时 ==========
        auto cpuBegin = std::chrono::steady_clock::now();
        squareCPU(h_x, h_cpu, N);
        auto cpuEnd = std::chrono::steady_clock::now();
        double cpu_ms = std::chrono::duration<double, std::milli>(cpuEnd - cpuBegin).count();

        // ========== GPU 内存 ==========
        float* d_x = NULL;
        float* d_y = NULL;
        CUDA_CHECK(cudaMalloc(&d_x, bytes));
        CUDA_CHECK(cudaMalloc(&d_y, bytes));

        // 预热：首次 kernel 启动包含上下文建立等一次性开销，先跑一次不计时
        CUDA_CHECK(cudaMemcpy(d_x, h_x, bytes, cudaMemcpyHostToDevice));
        squareLaunch(d_x, d_y, N);
        CUDA_CHECK(cudaDeviceSynchronize());

        // ========== GPU Total 计时：H2D + Kernel + D2H ==========
        auto totalBegin = std::chrono::steady_clock::now();
        CUDA_CHECK(cudaMemcpy(d_x, h_x, bytes, cudaMemcpyHostToDevice));

        // ========== GPU Kernel 计时：kernel 异步执行，必须同步后停止计时 ==========
        auto kernelBegin = std::chrono::steady_clock::now();
        squareLaunch(d_x, d_y, N);
        CUDA_CHECK(cudaGetLastError());
        CUDA_CHECK(cudaDeviceSynchronize());
        auto kernelEnd = std::chrono::steady_clock::now();

        CUDA_CHECK(cudaMemcpy(h_gpu, d_y, bytes, cudaMemcpyDeviceToHost));
        auto totalEnd = std::chrono::steady_clock::now();

        double kernel_ms = std::chrono::duration<double, std::milli>(kernelEnd - kernelBegin).count();
        double total_ms = std::chrono::duration<double, std::milli>(totalEnd - totalBegin).count();

        // ========== 结果验证 ==========
        int errors = 0;
        int firstErrorIdx = -1;
        for (int i = 0; i < N; i++) {
            if (fabs(h_cpu[i] - h_gpu[i]) > 1e-5f) {
                if (firstErrorIdx < 0) {
                    firstErrorIdx = i;
                }
                errors++;
            }
        }
        bool pass = (errors == 0);
        if (!pass) {
            allPass = false;
        }

        printf("N = %-9d CPU = %10.4f ms | Kernel = %10.4f ms | Total = %10.4f ms | ",
               N, cpu_ms, kernel_ms, total_ms);
        if (pass) {
            printf("Result Check: PASS\n");
        } else {
            printf("Result Check: FAIL (%d mismatches)\n", errors);
            printf("  first mismatch at index %d: CPU = %.6f, GPU = %.6f\n",
                   firstErrorIdx, h_cpu[firstErrorIdx], h_gpu[firstErrorIdx]);
            int shown = 0;
            for (int i = firstErrorIdx; i < N && shown < 5; i++) {
                if (fabs(h_cpu[i] - h_gpu[i]) > 1e-5f) {
                    printf("  mismatch at index %d: CPU = %.6f, GPU = %.6f\n",
                           i, h_cpu[i], h_gpu[i]);
                    shown++;
                }
            }
        }

        results[s].N = N;
        results[s].cpu_ms = cpu_ms;
        results[s].kernel_ms = kernel_ms;
        results[s].total_ms = total_ms;
        results[s].pass = pass;

        // ========== 释放资源 ==========
        CUDA_CHECK(cudaFree(d_x));
        CUDA_CHECK(cudaFree(d_y));
        free(h_x);
        free(h_cpu);
        free(h_gpu);
    }

    // ========== 汇总表格 ==========
    printf("\n| %10s | %14s | %16s | %14s | %6s |\n",
           "N", "CPU Time/ms", "GPU Kernel/ms", "GPU Total/ms", "Check");
    printf("|------------|----------------|------------------|----------------|--------|\n");
    for (int s = 0; s < sizeCount; s++) {
        printf("| %10d | %14.4f | %16.4f | %14.4f | %6s |\n",
               results[s].N, results[s].cpu_ms, results[s].kernel_ms,
               results[s].total_ms, results[s].pass ? "PASS" : "FAIL");
    }

    printf("\nResult Check: %s\n", allPass ? "PASS" : "FAIL");
    return allPass ? 0 : 1;
}
