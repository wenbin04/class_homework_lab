# 模块3：调试验证与效果复现报告

## AFL 覆盖率统计模块调试分析

**调研模块**：覆盖率统计模块（插桩、覆盖率统计、基于覆盖的反馈）

**调试环境**：
- 操作系统：Windows 11 + Docker (Ubuntu 22.04)
- AFL 版本：2.57b
- 调试工具：GDB, afl-showmap
- 测试程序：自编写的多分支密码检查程序

---

## 一、环境搭建

### 1.1 Docker 环境配置

由于 AFL 是 Linux 专用工具，在 Windows 上使用 Docker 容器运行。

**步骤1：启动 Ubuntu 容器**

```powershell
docker run -it --name afl-debug -v F:\project\AFL:/afl -w /afl ubuntu:22.04 bash
```

**【截图1】容器启动成功**
```
PS F:\project\AFL> docker run -it --name afl-debug -v F:\project\AFL:/afl -w /afl ubuntu:22.04 bash
root@b31e1f372dd6:/afl#
```

**步骤2：安装编译依赖**

```bash
apt update && apt install -y build-essential gcc make gdb
```

**【截图2】依赖安装完成**
```
Setting up g++ (4:11.2.0-1ubuntu1) ...
update-alternatives: using /usr/bin/g++ to provide /usr/bin/c++ (c++) in auto mode
Setting up build-essential (12.9ubuntu3) ...
Processing triggers for libc-bin (2.35-0ubuntu3.11) ...
root@b31e1f372dd6:/afl#
```

### 1.2 编译 AFL

**步骤3：编译 AFL（带调试符号）**

```bash
make clean && CFLAGS="-g -O0" make
```

**【截图3】AFL 编译成功**
```
[*] Checking for the ability to compile x86 code...
[+] Everything seems to be working, ready to compile.
cc -g -O0 -Wall -D_FORTIFY_SOURCE=2 -g -Wno-pointer-sign -DAFL_PATH=\"/usr/local/lib/afl\" afl-gcc.c -o afl-gcc -ldl
cc -g -O0 -Wall -D_FORTIFY_SOURCE=2 -g -Wno-pointer-sign -DAFL_PATH=\"/usr/local/lib/afl\" afl-fuzz.c -o afl-fuzz -ldl
cc -g -O0 -Wall -D_FORTIFY_SOURCE=2 -g -Wno-pointer-sign -DAFL_PATH=\"/usr/local/lib/afl\" afl-showmap.c -o afl-showmap -ldl
cc -g -O0 -Wall -D_FORTIFY_SOURCE=2 -g -Wno-pointer-sign -DAFL_PATH=\"/usr/local/lib/afl\" afl-as.c -o afl-as -ldl
ln -sf afl-as as
[*] Testing the CC wrapper and instrumentation output...
[+] All right, the instrumentation seems to be working!
[+] All done! Be sure to review README - it's pretty short and useful.
```

---

## 二、极简测试案例设计

### 2.1 案例说明

设计了一个包含多个条件分支的密码检查程序，用于验证 AFL 的覆盖率统计机制。

**设计思路**：
- 程序包含 7 个条件分支
- 不同输入会触发不同的分支路径
- 可以清晰观察覆盖率变化

### 2.2 测试程序源码 (test_program.c)

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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
                
                /* 分支 5: 第四个字符检查 */
                if (input[3] == 'D') {
                    printf("[Branch 5] MAGIC PASSWORD FOUND!\n");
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
    
    len = read(0, buf, sizeof(buf) - 1);
    if (len < 1) {
        printf("Error: No input provided\n");
        return 1;
    }
    
    buf[len] = '\0';
    if (len > 0 && buf[len-1] == '\n') {
        buf[len-1] = '\0';
    }
    
    printf("=== Input: '%s' (len=%zd) ===\n", buf, len);
    int result = check_password(buf);
    printf("=== Result: %s ===\n", result ? "SUCCESS" : "FAILED");
    
    return result ? 0 : 1;
}
```

### 2.3 使用 AFL 插桩编译

```bash
cd debug_guide
AFL_PATH=.. ../afl-gcc -g -o test_coverage test_program.c
```

**【截图4】插桩编译结果**
```
root@b31e1f372dd6:/afl/debug_guide# AFL_PATH=.. ../afl-gcc -g -o test_coverage test_program.c
afl-cc 2.57b by <lcamtuf@google.com>
afl-as 2.57b by <lcamtuf@google.com>
[+] Instrumented 18 locations (64-bit, non-hardened mode, ratio 100%).
```

**分析**：AFL 在程序中插桩了 **18 个位置**，这些位置对应程序中的基本块入口点。

---

## 三、调试验证

### 3.1 使用 afl-showmap 观察覆盖率

#### 3.1.1 测试输入 "test"

```bash
echo "test" | ../afl-showmap -m none -o /dev/stdout ./test_coverage
```

**【截图5】输入 "test" 的覆盖率**
```
afl-showmap 2.57b by <lcamtuf@google.com>
[*] Executing './test_coverage'...

-- Program output begins --
=== Input: 'test' (len=5) ===
[Default] Password check failed
=== Result: FAILED ===
-- Program output ends --
021604:1
022098:1
025004:1
032572:1
040665:1
053739:1
055209:1
057174:1
061521:1
[+] Captured 9 tuples in '/dev/stdout'.
```

**分析**：
- 输入 "test" 覆盖了 **9 条边**
- 触发了默认路径（未匹配任何特殊分支）
- 边 ID 如 021604、022098 等表示程序执行时经过的控制流转移

#### 3.1.2 测试输入 "ABCD"（触发深层分支）

```bash
echo "ABCD" | ../afl-showmap -m none -o /dev/stdout ./test_coverage
```

**【截图6】输入 "ABCD" 的覆盖率**
```
afl-showmap 2.57b by <lcamtuf@google.com>
[*] Executing './test_coverage'...

-- Program output begins --
=== Input: 'ABCD' (len=5) ===
[Branch 2] First char is 'A'
[Branch 3] Second char is 'B'
[Branch 4] Third char is 'C'
[Branch 5] MAGIC PASSWORD FOUND!
=== Result: SUCCESS ===
-- Program output ends --
017595:1
022098:1
032572:1
040665:1
053739:1
055209:1
057174:1
058554:1
059886:1
[+] Captured 9 tuples in '/dev/stdout'.
```

**分析**：
- 输入 "ABCD" 触发了 Branch 2, 3, 4, 5（四层嵌套条件）
- 同样覆盖 9 条边，但**边 ID 不同**
- 新出现的边：017595, 058554, 059886
- 消失的边：021604, 025004, 061521

#### 3.1.3 测试输入 "XY00"（触发另一分支路径）

```bash
echo "XY00" | ../afl-showmap -m none -o /dev/stdout ./test_coverage
```

**【截图7】输入 "XY00" 的覆盖率**
```
afl-showmap 2.57b by <lcamtuf@google.com>
[*] Executing './test_coverage'...

-- Program output begins --
=== Input: 'XY00' (len=5) ===
[Branch 6] Special input starting with 'X'
[Branch 7] XY pattern detected!
[Default] Password check failed
=== Result: FAILED ===
-- Program output ends --
000352:1
005749:1
018783:1
021604:1
022098:1
032572:1
040665:1
053739:1
055209:1
057174:1
[+] Captured 10 tuples in '/dev/stdout'.
```

**分析**：
- 输入 "XY00" 触发了 Branch 6 和 Branch 7
- 覆盖了 **10 条边**（比其他输入多 1 条）
- 新出现的边：000352, 005749, 018783

#### 3.1.4 覆盖率对比汇总

```bash
wc -l /tmp/cov_*.txt
```

**【截图8】三个输入的覆盖率统计对比**
```
=== 覆盖率统计 ===
  9 /tmp/cov_abcd.txt
  9 /tmp/cov_test.txt
 10 /tmp/cov_xy.txt
 28 total

=== test vs ABCD 差异 ===
1c1
< 021604:1
---
> 017595:1
3d2
< 025004:1
9c8,9
< 061521:1
---
> 058554:1
> 059886:1
```

**结论**：不同输入触发不同的代码路径，产生不同的边覆盖。

---

### 3.2 GDB 断点调试

#### 3.2.1 调试目标

通过 GDB 断点调试，观察：
1. `setup_shm()` - 共享内存初始化过程
2. `trace_bits` - 覆盖率 bitmap 的变化
3. 验证边 ID 与 trace_bits 索引的对应关系

#### 3.2.2 启动 GDB 调试

```bash
echo "test" > /tmp/input.txt
gdb -q ./afl-showmap
```

**【截图9】GDB 启动**
```
root@b31e1f372dd6:/afl# gdb -q ./afl-showmap
Reading symbols from ./afl-showmap...
(gdb)
```

#### 3.2.3 设置断点

```gdb
(gdb) break setup_shm
Breakpoint 1 at 0x2c1b: file afl-showmap.c, line 152.
(gdb) break run_target
Breakpoint 2 at 0x34fb: file afl-showmap.c, line 250.
```

#### 3.2.4 运行程序并观察 setup_shm

```gdb
(gdb) run -m none -o /tmp/out.txt ./debug_guide/test_coverage < /tmp/input.txt
```

**【截图10】setup_shm 断点命中**
```
Starting program: /afl/afl-showmap -m none -o /tmp/out.txt ./debug_guide/test_coverage < /tmp/input.txt
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/lib/x86_64-linux-gnu/libthread_db.so.1".

Breakpoint 1, setup_shm () at afl-showmap.c:152
152       shm_id = shmget(IPC_PRIVATE, MAP_SIZE, IPC_CREAT | IPC_EXCL | 0600);
```

**观察关键变量：**

```gdb
(gdb) print (1 << 16)
$1 = 65536

(gdb) next
(gdb) print shm_id
$2 = 12

(gdb) next 4
(gdb) print trace_bits
$3 = (u8 *) 0x7f1aa0106000 ""
```

**【截图11】关键变量值**
```
(gdb) print (1 << 16)
$1 = 65536                        # MAP_SIZE = 64KB

(gdb) print shm_id
$2 = 12                           # 共享内存 ID

(gdb) print trace_bits
$3 = (u8 *) 0x7f1aa0106000 ""     # trace_bits 指针地址
```

**分析**：
- **MAP_SIZE = 65536 字节 (64KB)**：这是覆盖率 bitmap 的大小
- **shm_id = 12**：系统分配的共享内存标识符
- **trace_bits = 0x7f1aa0106000**：指向共享内存区域的指针

#### 3.2.5 观察执行前后 trace_bits 变化

**执行目标程序前：**

```gdb
(gdb) x/16bx trace_bits
```

**【截图12】执行前 trace_bits 内容（全为 0）**
```
(gdb) x/16bx trace_bits
0x7f1aa0106000: 0x00    0x00    0x00    0x00    0x00    0x00    0x00    0x00
0x7f1aa0106008: 0x00    0x00    0x00    0x00    0x00    0x00    0x00    0x00
```

**执行目标程序：**

```gdb
(gdb) continue
Breakpoint 2, run_target (argv=0x7ffdd5610430) at afl-showmap.c:250
(gdb) finish
```

**【截图13】目标程序执行完成**
```
(gdb) finish
Run till exit from #0  run_target (argv=0x7ffdd5610430) at afl-showmap.c:250
-- Program output begins --
[Detaching after fork from child process 11455]
=== Input: 'test' (len=5) ===
[Default] Password check failed
=== Result: FAILED ===
-- Program output ends --
main (argc=6, argv=0x7ffdd5610408) at afl-showmap.c:783
783       tcnt = write_results();
```

**执行后检查 trace_bits：**

```gdb
(gdb) print trace_bits[21604]
$4 = 1 '\001'

(gdb) print trace_bits[22098]
$5 = 1 '\001'

(gdb) print trace_bits[25004]
$6 = 1 '\001'

(gdb) print trace_bits[17595]
$7 = 0 '\000'
```

**【截图14】执行后 trace_bits 关键索引值**
```
(gdb) print trace_bits[21604]
$4 = 1 '\001'              # 边 21604 执行了 1 次 ✓

(gdb) print trace_bits[22098]
$5 = 1 '\001'              # 边 22098 执行了 1 次 ✓

(gdb) print trace_bits[25004]
$6 = 1 '\001'              # 边 25004 执行了 1 次 ✓

(gdb) print trace_bits[17595]
$7 = 0 '\000'              # 边 17595 未执行（这是 ABCD 才触发的边）✓
```

**关键发现**：
1. afl-showmap 输出的边 ID（如 21604）直接对应 `trace_bits` 数组的索引
2. 输入 "test" 时，边 21604 被执行 1 次，而边 17595（"ABCD" 特有的边）值为 0
3. 这验证了 AFL 的覆盖率公式：`trace_bits[cur_loc ^ prev_loc]++`

---

### 3.3 AFL Fuzzing 实际运行

#### 3.3.1 准备种子文件

```bash
mkdir -p input output
echo "test" > input/seed1
echo "ABCD" > input/seed2
echo "XYZ" > input/seed3
```

#### 3.3.2 启动 AFL Fuzzer

```bash
export AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1
../afl-fuzz -i input -o output -- ./test_coverage
```

**【截图15】AFL Fuzzer 运行界面**
```
                    american fuzzy lop 2.57b (test_coverage)

┌─ process timing ─────────────────────────────────────┬─ overall results ─────┐
│        run time : 0 days, 0 hrs, 4 min, 41 sec       │  cycles done : 85     │
│   last new path : 0 days, 0 hrs, 4 min, 34 sec       │  total paths : 11     │
│ last uniq crash : none seen yet                      │ uniq crashes : 0      │
│  last uniq hang : none seen yet                      │   uniq hangs : 0      │
├─ cycle progress ────────────────────┬─ map coverage ─┴───────────────────────┤
│  now processing : 3 (27.27%)        │    map density : 0.01% / 0.04%         │
│ paths timed out : 0 (0.00%)         │ count coverage : 1.00 bits/tuple       │
├─ stage progress ────────────────────┼─ findings in depth ────────────────────┤
│  now trying : splice 13             │ favored paths : 8 (72.73%)             │
│ stage execs : 31/32 (96.88%)        │  new edges on : 9 (81.82%)             │
│ total execs : 405k                  │ total crashes : 0 (0 unique)           │
│  exec speed : 1591/sec              │  total tmouts : 25 (1 unique)          │
├─ fuzzing strategy yields ───────────┴───────────────┬─ path geometry ────────┤
│   bit flips : 4/400, 0/389, 1/367                   │    levels : 3          │
│  byte flips : 0/50, 0/39, 0/17                      │   pending : 0          │
│ arithmetics : 1/2794, 0/250, 0/0                    │  pend fav : 0          │
│  known ints : 0/284, 0/1092, 0/748                  │ own finds : 6          │
│  dictionary : 0/0, 0/0, 0/0                         │  imported : n/a        │
│       havoc : 0/180k, 0/218k                        │ stability : 100.00%    │
│        trim : 2.50%/8, 0.00%                        ├────────────────────────┘
└─────────────────────────────────────────────────────┘          [cpu000:  7%]
```

**界面关键指标分析**：

| 指标 | 值 | 说明 |
|------|-----|------|
| total paths | 11 | 发现了 11 条不同的执行路径 |
| own finds | 6 | AFL 通过变异新发现了 6 条路径 |
| map density | 0.04% | 当前覆盖了 bitmap 的 0.04% |
| total execs | 405k | 总共执行了 40.5 万次 |
| exec speed | 1591/sec | 每秒执行约 1591 次 |
| stability | 100.00% | 程序行为完全确定性 |

#### 3.3.3 查看发现的新种子

```bash
ls -la output/queue/
```

**【截图16】AFL 发现的种子队列**
```
root@b31e1f372dd6:/afl/debug_guide# ls -la output/queue/
total 0
drwx------ 1 root root 4096 Jan  4 10:19 .
drwxr-xr-x 1 root root 4096 Jan  4 10:19 ..
drwx------ 1 root root 4096 Jan  4 10:19 .state
-rw-r--r-- 2 root root    5 Jan  4 10:11 id:000000,orig:seed1
-rw-r--r-- 2 root root    5 Jan  4 10:11 id:000001,orig:seed2
-rw-r--r-- 2 root root    4 Jan  4 10:11 id:000002,orig:seed3
-rw-r--r-- 2 root root    4 Jan  4 09:50 id:000003,orig:seed4
-rw-r--r-- 2 root root    3 Jan  4 09:50 id:000004,orig:seed5
-rw------- 1 root root    4 Jan  4 10:19 id:000005,src:000000,op:flip1,pos:4,+cov
-rw------- 1 root root    5 Jan  4 10:19 id:000006,src:000000,op:arith8,pos:0,val:-28,+cov
-rw------- 1 root root    5 Jan  4 10:19 id:000007,src:000001,op:flip1,pos:1,+cov
-rw------- 1 root root    5 Jan  4 10:19 id:000008,src:000001,op:flip1,pos:2,+cov
-rw------- 1 root root    5 Jan  4 10:19 id:000009,src:000001,op:flip1,pos:3,+cov
-rw------- 1 root root    5 Jan  4 10:19 id:000010,src:000006,op:flip4,pos:1,+cov
```

**文件名解析**：
- `src:000000` - 来源种子 ID
- `op:arith8` - 使用的变异算子（8位算术运算）
- `pos:0` - 变异位置
- `val:-28` - 变异值
- `+cov` - 产生了新覆盖

#### 3.3.4 查看新发现种子的内容

```bash
cat output/queue/id:000006,*
```

**【截图17】AFL 新发现的种子内容**
```
=== 原始种子 seed1 ===
test

=== 新发现的种子 id:000006 ===
Xest
```

**关键发现**：
- AFL 通过对 "test" 的第一个字节进行算术变异
- 将 't' (0x74) 减去 28 得到 'X' (0x58)
- "Xest" 触发了 Branch 6（以 'X' 开头的特殊分支）
- 因此被保存为新的测试用例

#### 3.3.5 验证新发现种子的覆盖率

```bash
echo "Xest" | ../afl-showmap -m none -o /dev/stdout ./test_coverage
```

**【截图18】新种子 "Xest" 的覆盖率**
```
afl-showmap 2.57b by <lcamtuf@google.com>
[*] Executing './test_coverage'...

-- Program output begins --
=== Input: 'Xest' (len=5) ===
[Branch 6] Special input starting with 'X'
[Default] Password check failed
=== Result: FAILED ===
-- Program output ends --
015659:1
018783:1
021604:1
022098:1
032572:1
040665:1
053739:1
055209:1
057174:1
[+] Captured 9 tuples in '/dev/stdout'.
```

**分析**：
- "Xest" 触发了 Branch 6
- 产生了新的边 ID：015659, 018783
- 这些边在原始 "test" 输入中没有出现
- **这就是覆盖率驱动 fuzzing 的核心机制**

---

## 四、核心模块逻辑总结

### 4.1 覆盖率统计原理

AFL 使用**边覆盖率（Edge Coverage）**而非基本块覆盖率：

```
覆盖率计算公式：
trace_bits[cur_loc XOR prev_loc]++

- cur_loc: 当前基本块的随机编译时 ID
- prev_loc: 上一个基本块的 ID
- XOR: 确保 A→B 和 B→A 是不同的边
```

### 4.2 核心数据结构

| 变量名 | 类型 | 大小 | 说明 |
|--------|------|------|------|
| trace_bits | u8* | 64KB | 共享内存 bitmap，记录边执行次数 |
| virgin_bits | u8[65536] | 64KB | 记录尚未被覆盖的边 |
| shm_id | int | - | 共享内存标识符 |

### 4.3 核心函数调用栈

```
main()
├── setup_shm()          # 创建 64KB 共享内存
│   ├── shmget()         # 分配共享内存，返回 shm_id
│   ├── setenv()         # 设置 __AFL_SHM_ID 环境变量
│   └── shmat()          # 附加到 trace_bits 指针
├── run_target()         # 执行目标程序
│   ├── fork()           # 创建子进程
│   ├── execv()          # 子进程执行被测程序
│   │   └── [插桩代码写入 trace_bits]
│   └── waitpid()        # 等待子进程结束
└── write_results()      # 输出覆盖率结果
    └── 遍历 trace_bits 输出非零项
```

### 4.4 插桩代码分析（afl-as.h）

每个基本块入口处注入的汇编代码：

```asm
# 64位 trampoline 代码
leaq -(128+24)(%rsp), %rsp    # 保存寄存器
movq %rdx,  0(%rsp)
movq %rcx,  8(%rsp)
movq %rax, 16(%rsp)
movq $0x<随机ID>, %rcx         # 当前基本块 ID
call __afl_maybe_log           # 调用日志函数
movq 16(%rsp), %rax            # 恢复寄存器
movq  8(%rsp), %rcx
movq  0(%rsp), %rdx
leaq (128+24)(%rsp), %rsp
```

`__afl_maybe_log` 核心逻辑：

```asm
__afl_store:
    xorq __afl_prev_loc(%rip), %rcx   # cur_loc XOR prev_loc
    movq %rcx, __afl_prev_loc(%rip)   # 更新 prev_loc
    shrq $1, %rcx                      # prev_loc = cur_loc >> 1
    incb (%rdx, %rcx, 1)               # trace_bits[edge_id]++
```

---

## 五、调试结论验证

### 5.1 理论预期 vs 实际观察

| 验证项 | 理论预期 | 实际观察 | 结论 |
|--------|----------|----------|------|
| MAP_SIZE | 64KB (65536 字节) | `print (1 << 16)` = 65536 | ✓ 一致 |
| trace_bits 初始值 | 全 0 | `x/16bx trace_bits` 全 0 | ✓ 一致 |
| 执行后边计数 | 被执行的边值 > 0 | `trace_bits[21604] = 1` | ✓ 一致 |
| 未执行边值 | 值为 0 | `trace_bits[17595] = 0` | ✓ 一致 |
| 不同输入不同覆盖 | 边 ID 集合不同 | test vs ABCD 边集合不同 | ✓ 一致 |
| 新覆盖保存种子 | 发现新边则保存 | "Xest" 因新边被保存 | ✓ 一致 |

### 5.2 调试验证总结

通过本次调试，验证了以下核心逻辑：

1. **插桩机制**：AFL 在编译时通过 afl-as 在每个基本块入口注入追踪代码
2. **共享内存**：使用 64KB 的共享内存作为覆盖率 bitmap
3. **边覆盖计算**：使用 `cur_loc XOR prev_loc` 作为边的唯一标识
4. **反馈驱动**：发现新覆盖的输入被保存到队列，用于后续变异

---

## 六、效果复现（可选）

### 6.1 修改思路

修改 `has_new_bits()` 函数的返回值，观察对 fuzzing 行为的影响。

**原代码逻辑**：
```c
// afl-fuzz.c 约 970 行
if (ret && virgin_map == virgin_bits) bitmap_changed = 1;
return ret;  // ret: 0=无变化, 1=计数变化, 2=新边
```

**修改方案**：
- 方案 A：`return 0;` - 永不报告新覆盖
- 方案 B：`return 2;` - 永远报告新覆盖

### 6.2 预期效果

| 修改 | 预期行为 |
|------|----------|
| `return 0` | 只保留初始种子，不会发现新路径 |
| `return 2` | 队列快速膨胀，保存大量无意义变异 |

### 6.3 实验建议

若需进行效果复现实验，可按以下步骤操作：

1. 备份原文件：`cp afl-fuzz.c afl-fuzz.c.bak`
2. 修改 `has_new_bits()` 返回值
3. 重新编译：`make clean && make`
4. 运行 fuzzer 并观察 `total paths` 和 `own finds` 的变化

---

## 七、总结

本次调试验证了 AFL 覆盖率统计模块的核心机制：

1. **环境搭建**：成功在 Docker 环境中编译运行 AFL
2. **插桩编译**：使用 afl-gcc 成功插桩测试程序（18 个位置）
3. **覆盖率观察**：通过 afl-showmap 观察到不同输入产生不同的边覆盖
4. **GDB 调试**：通过断点调试验证了 trace_bits 的工作机制
5. **Fuzzing 验证**：观察到 AFL 通过覆盖率反馈发现新路径的过程

**核心结论**：AFL 的覆盖率统计模块通过共享内存 bitmap 记录边的执行情况，利用 `cur_loc XOR prev_loc` 公式计算边 ID，实现了高效的覆盖率驱动模糊测试。
