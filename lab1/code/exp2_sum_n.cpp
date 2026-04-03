#include <iostream>
#include <windows.h>
#include <cstring>
#include <cmath>
#include <cstdio>

using namespace std;

// 测试多种问题规模（取 2 的幂，增加小规模以充分展示指令级并行效果）
const int SIZES[] = {256, 512, 1024, 2048, 4096, 8192, 16384, 32768,
                     65536, 131072, 262144, 524288, 1048576, 2097152, 4194304};
const int NUM_SIZES = sizeof(SIZES) / sizeof(SIZES[0]);

const int MAX_N = 4194304; // 4M

// 全局数组
double a_orig[MAX_N]; // 原始数据（不被修改）
double a_work[MAX_N]; // 递归算法用的工作数组

// 初始化数据：a[i] = i + 1
void init(int n) {
    for (int i = 0; i < n; i++)
        a_orig[i] = (double)(i + 1);
}

// 算法1：平凡算法（链式累加）
// 每条加法指令依赖上一条的结果，流水线无法并发
double chain_sum(int n) {
    double sum = 0.0;
    for (int i = 0; i < n; i++)
        sum += a_orig[i];
    return sum;
}

// 算法2：两路链式累加
// 两条独立的累加链，可利用超标量 CPU 的多条流水线并发执行
double two_way_sum(int n) {
    double sum1 = 0.0, sum2 = 0.0;
    for (int i = 0; i < n; i += 2) {
        sum1 += a_orig[i];
        sum2 += a_orig[i + 1];
    }
    return sum1 + sum2;
}

// 算法2b：四路链式累加
// 四条独立的累加链，进一步利用超标量 CPU 的多条浮点流水线
double four_way_sum(int n) {
    double sum1 = 0.0, sum2 = 0.0, sum3 = 0.0, sum4 = 0.0;
    for (int i = 0; i < n; i += 4) {
        sum1 += a_orig[i];
        sum2 += a_orig[i + 1];
        sum3 += a_orig[i + 2];
        sum4 += a_orig[i + 3];
    }
    return (sum1 + sum2) + (sum3 + sum4);
}

// 算法3：递归求和（二重循环实现）
// 两两相加 → 中间结果再两两相加 → … → 最终结果
// 每一层内的加法互不依赖，适合指令级并行
double recursive_sum(int n) {
    memcpy(a_work, a_orig, n * sizeof(double));
    for (int m = n; m > 1; m /= 2)
        for (int i = 0; i < m / 2; i++)
            a_work[i] = a_work[i * 2] + a_work[i * 2 + 1];
    return a_work[0];
}

int main() {
    LARGE_INTEGER freq, start, end;
    QueryPerformanceFrequency(&freq);

    printf("%-10s | %-15s | %-15s | %-15s | %-15s | %-10s | %-10s | %-10s | %s\n",
           "N", "Chain (ms)", "TwoWay (ms)", "FourWay (ms)", "Recursive (ms)",
           "Spd(2way)", "Spd(4way)", "Spd(rec)", "Verify");
    printf("-----------|-----------------|-----------------|-----------------|-----------------|------------|------------|------------|-------\n");

    FILE* csv = fopen("exp2_result.csv", "w");
    if (csv) fprintf(csv, "n,chain_ms,two_way_ms,four_way_ms,recursive_ms,speedup_2way,speedup_4way,speedup_rec\n");

    for (int s = 0; s < NUM_SIZES; s++) {
        int n = SIZES[s];
        init(n);

// 根据问题规模决定重复次数
        int repeat = 1;
        if (n <= 512) repeat = 50000;
        else if (n <= 2048) repeat = 20000;
        else if (n <= 4096) repeat = 10000;
        else if (n <= 16384) repeat = 2000;
        else if (n <= 65536) repeat = 500;
        else if (n <= 262144) repeat = 100;
        else if (n <= 1048576) repeat = 20;
        else repeat = 5;

        // 测试链式算法
        double res_chain = 0;
        QueryPerformanceCounter(&start);
        for (int r = 0; r < repeat; r++)
            res_chain = chain_sum(n);
        QueryPerformanceCounter(&end);
        double chain_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart / repeat;

        // 测试两路链式算法
        double res_2way = 0;
        QueryPerformanceCounter(&start);
        for (int r = 0; r < repeat; r++)
            res_2way = two_way_sum(n);
        QueryPerformanceCounter(&end);
        double two_way_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart / repeat;

        // 测试四路链式算法
        double res_4way = 0;
        QueryPerformanceCounter(&start);
        for (int r = 0; r < repeat; r++)
            res_4way = four_way_sum(n);
        QueryPerformanceCounter(&end);
        double four_way_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart / repeat;

        // 测试递归算法
        double res_rec = 0;
        QueryPerformanceCounter(&start);
        for (int r = 0; r < repeat; r++)
            res_rec = recursive_sum(n);
        QueryPerformanceCounter(&end);
        double rec_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart / repeat;

        // 正确性验证：理论结果 sum(1..n) = n*(n+1)/2
        double expected = (double)n * (n + 1) / 2.0;
        // 浮点数累加顺序不同可能有微小差异，用相对误差判断
        bool ok = (fabs(res_chain - expected) / expected < 1e-6) &&
                  (fabs(res_2way - expected) / expected < 1e-6) &&
                  (fabs(res_4way - expected) / expected < 1e-6) &&
                  (fabs(res_rec  - expected) / expected < 1e-6);

        double spd_2way = chain_ms / two_way_ms;
        double spd_4way = chain_ms / four_way_ms;
        double spd_rec  = chain_ms / rec_ms;

        printf("%-10d | %-15.4f | %-15.4f | %-15.4f | %-15.4f | %-10.2fx | %-10.2fx | %-10.2fx | %s\n",
               n, chain_ms, two_way_ms, four_way_ms, rec_ms, spd_2way, spd_4way, spd_rec, ok ? "PASS" : "FAIL");

        if (csv) fprintf(csv, "%d,%.6f,%.6f,%.6f,%.6f,%.4f,%.4f,%.4f\n",
                         n, chain_ms, two_way_ms, four_way_ms, rec_ms, spd_2way, spd_4way, spd_rec);
    }

    if (csv) {
        fclose(csv);
        cout << endl << "CSV saved to exp2_result.csv" << endl;
    }

    return 0;
}
