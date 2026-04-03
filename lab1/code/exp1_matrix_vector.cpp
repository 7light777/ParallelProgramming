#include <iostream>
#include <windows.h>
#include <cstring>
#include <cstdio>

using namespace std;

// 测试多种问题规模（加密采样点，覆盖 L1→L2→L3→主存 各层级边界）
const int SIZES[] = {64, 96, 128, 192, 256, 384, 512, 640, 768,
                     1024, 1280, 1536, 2048, 2560, 3072, 4096};
const int NUM_SIZES = sizeof(SIZES) / sizeof(SIZES[0]);

// 最大规模
const int MAX_N = 4096;

// 全局数组（避免栈溢出）
double b[MAX_N][MAX_N]; // n x n 矩阵
double a[MAX_N];        // 长度为 n 的向量
double sum1[MAX_N];     // 平凡算法结果
double sum2[MAX_N];     // 优化算法结果

// 初始化矩阵和向量：b[i][j] = i + j, a[i] = i
void init(int n) {
    for (int i = 0; i < n; i++) {
        a[i] = (double)i;
        for (int j = 0; j < n; j++)
            b[i][j] = (double)(i + j);
    }
}

// 平凡算法：逐列访问矩阵元素（空间局部性差）
// 外层循环遍历列 i，内层遍历行 j
void naive_algorithm(int n) {
    for (int i = 0; i < n; i++) {
        sum1[i] = 0.0;
        for (int j = 0; j < n; j++)
            sum1[i] += b[j][i] * a[j]; // 按列访问 b，cache 不友好
    }
}

// Cache 优化算法：逐行访问矩阵元素（空间局部性好）
// 外层循环遍历行 j，内层遍历列 i
void optimized_algorithm(int n) {
    for (int i = 0; i < n; i++)
        sum2[i] = 0.0;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++)
            sum2[i] += b[j][i] * a[j]; // 按行访问 b，cache 友好
}

// 验证两种算法结果是否一致
bool verify(int n) {
    for (int i = 0; i < n; i++) {
        if (sum1[i] != sum2[i]) {
            cout << "  [ERROR] Mismatch at i=" << i
                 << ": naive=" << sum1[i] << ", opt=" << sum2[i] << endl;
            return false;
        }
    }
    return true;
}

int main() {
    LARGE_INTEGER freq, start, end;
    QueryPerformanceFrequency(&freq);

    printf("%-8s | %-18s | %-18s | %-10s | %s\n",
           "N", "Naive (ms)", "Optimized (ms)", "Speedup", "Verify");
    printf("---------|--------------------|--------------------|------------|-------\n");

    FILE* csv = fopen("exp1_result.csv", "w");
    if (csv) fprintf(csv, "n,naive_ms,optimized_ms,speedup\n");

    for (int s = 0; s < NUM_SIZES; s++) {
        int n = SIZES[s];
        init(n);

        int repeat = 1;
        if (n <= 128) repeat = 200;
        else if (n <= 256) repeat = 50;
        else if (n <= 512) repeat = 10;
        else if (n <= 1024) repeat = 5;
        else if (n <= 2048) repeat = 2;

       // 测试平凡算法
        QueryPerformanceCounter(&start);
        for (int r = 0; r < repeat; r++)
            naive_algorithm(n);
        QueryPerformanceCounter(&end);
        double naive_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart / repeat;

        // 测试优化算法
        QueryPerformanceCounter(&start);
        for (int r = 0; r < repeat; r++)
            optimized_algorithm(n);
        QueryPerformanceCounter(&end);
        double opt_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart / repeat;

        // 正确性验证
        memset(sum1, 0, sizeof(sum1));
        memset(sum2, 0, sizeof(sum2));
        naive_algorithm(n);
        optimized_algorithm(n);
        bool ok = verify(n);

        double speedup = naive_ms / opt_ms;

        printf("%-8d | %-18.4f | %-18.4f | %-10.2fx | %s\n",
               n, naive_ms, opt_ms, speedup, ok ? "PASS" : "FAIL");

        if (csv) fprintf(csv, "%d,%.6f,%.6f,%.4f\n", n, naive_ms, opt_ms, speedup);
    }

    if (csv) {
        fclose(csv);
        cout << endl << "CSV 已保存 exp1_result.csv" << endl;
    }

    return 0;
}
