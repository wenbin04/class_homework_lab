/*
 * AFL 覆盖率统计模块调试案例
 * 
 * 这是一个极简测试程序，包含多个条件分支用于演示覆盖率统计
 * 
 * 编译命令（使用 AFL 插桩）：
 *   AFL_PATH=.. ../afl-gcc -o test_coverage test_program.c
 * 
 * 或者使用普通 GCC 编译（无插桩，用于对比）：
 *   gcc -o test_coverage_no_afl test_program.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* 简单的密码检查函数 - 用于演示分支覆盖 */
int check_password(const char* input) {
    /* 分支 1: 长度检查 */
    if (strlen(input) < 4) {
        printf("[Branch 1] Password too short!\n");
        return 0;
    }

    /* 分支 2: 第一个字符检查 */
    if (input[0] == 'A') {
        printf("[Branch 2] First char is 'A'\n");
        
        /* 分支 3: 第二个字符检查 */
        if (input[1] == 'B') {
            printf("[Branch 3] Second char is 'B'\n");
            
            /* 分支 4: 第三个字符检查 */
            if (input[2] == 'C') {
                printf("[Branch 4] Third char is 'C'\n");
                
                /* 分支 5: 第四个字符检查 - 最深层分支 */
                if (input[3] == 'D') {
                    printf("[Branch 5] MAGIC PASSWORD FOUND!\n");
                    /* 这里可以模拟一个 bug，比如触发崩溃 */
                    // abort();  // 取消注释可测试 crash 发现能力
                    return 1;
                }
            }
        }
    }
    
    /* 分支 6: 特殊字符检查 */
    if (input[0] == 'X') {
        printf("[Branch 6] Special input starting with 'X'\n");
        
        if (input[1] == 'Y') {
            printf("[Branch 7] XY pattern detected!\n");
        }
    }
    
    printf("[Default] Password check failed\n");
    return 0;
}

int main(int argc, char** argv) {
    char buf[32];
    ssize_t len;
    
    /* 从标准输入读取数据 */
    len = read(0, buf, sizeof(buf) - 1);
    
    if (len < 1) {
        printf("Error: No input provided\n");
        return 1;
    }
    
    buf[len] = '\0';
    
    /* 移除换行符 */
    if (len > 0 && buf[len-1] == '\n') {
        buf[len-1] = '\0';
    }
    
    printf("=== Input: '%s' (len=%zd) ===\n", buf, len);
    
    /* 检查密码 */
    int result = check_password(buf);
    
    printf("=== Result: %s ===\n", result ? "SUCCESS" : "FAILED");
    
    return result ? 0 : 1;
}
