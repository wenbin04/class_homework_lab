# AFL 覆盖率统计模块核心原理说明

## 一、核心概念

### 1.1 边覆盖率（Edge Coverage）

AFL 使用**边覆盖率**而非传统的基本块覆盖率：

```
基本块覆盖率: 只记录哪些代码块被执行
边覆盖率:     记录代码块之间的转移关系（A→B）
```

**优势**：能够区分 `A→B→C` 和 `A→C→B` 这两种不同的执行路径

### 1.2 覆盖率公式

```c
// 核心算法（afl-as.h 中的汇编代码）
cur_loc = <当前基本块的随机编译时ID>
shared_mem[cur_loc ^ prev_loc]++
prev_loc = cur_loc >> 1
```

**解释**：
- `cur_loc`: 编译时为每个基本块分配的随机 ID
- `prev_loc`: 上一个执行的基本块 ID（右移1位，防止 A→A 的自环为0）
- `XOR`: 保证 A→B 和 B→A 产生不同的哈希值
- `shared_mem`: 64KB 的共享内存 bitmap

---

## 二、核心数据结构

### 2.1 trace_bits（共享内存 bitmap）

```c
// afl-fuzz.c 第151行
EXP_ST u8* trace_bits;  /* SHM with instrumentation bitmap */

// 大小定义（config.h）
#define MAP_SIZE_POW2  16
#define MAP_SIZE       (1 << MAP_SIZE_POW2)  // 65536 字节 = 64KB
```

**结构**：
- 64KB 的字节数组
- 每个字节对应一条"边"（A→B 的转移）
- 字节值表示该边的执行次数

### 2.2 virgin_bits（未覆盖区域）

```c
// afl-fuzz.c 第153行
EXP_ST u8 virgin_bits[MAP_SIZE];  /* Regions yet untouched by fuzzing */
```

**作用**：
- 初始值全为 0xFF（255）
- 每发现一条新边，对应位会被清零
- 用于快速判断是否有新覆盖

---

## 三、核心函数详解

### 3.1 setup_shm() - 初始化共享内存

```c
// afl-fuzz.c 第1371行
EXP_ST void setup_shm(void) {
    // 1. 初始化 virgin_bits 为全 0xFF
    if (!in_bitmap) memset(virgin_bits, 255, MAP_SIZE);
    
    // 2. 创建共享内存
    shm_id = shmget(IPC_PRIVATE, MAP_SIZE, IPC_CREAT | IPC_EXCL | 0600);
    
    // 3. 将共享内存 ID 传递给子进程
    setenv(SHM_ENV_VAR, shm_str, 1);  // __AFL_SHM_ID
    
    // 4. 附加共享内存
    trace_bits = shmat(shm_id, NULL, 0);
}
```

**共享内存机制**：
```
┌─────────────┐         共享内存          ┌─────────────┐
│  afl-fuzz   │ ←───── trace_bits ──────→ │ 被测程序    │
│ (父进程)    │         (64KB)            │ (子进程)    │
└─────────────┘                           └─────────────┘
                    ↑
              子进程执行时写入
              父进程执行后读取
```

### 3.2 has_new_bits() - 检测新覆盖

```c
// afl-fuzz.c 第907行
static inline u8 has_new_bits(u8* virgin_map) {
    u64* current = (u64*)trace_bits;
    u64* virgin  = (u64*)virgin_map;
    u8   ret = 0;
    
    while (i--) {
        // 快速路径：大多数情况下没有新覆盖
        if (unlikely(*current) && unlikely(*current & *virgin)) {
            // 检查是新边还是仅计数变化
            if (vir[x] == 0xff) ret = 2;  // 新边
            else ret = 1;                   // 仅计数变化
            
            // 更新 virgin_map
            *virgin &= ~*current;
        }
        current++;
        virgin++;
    }
    return ret;
}
```

**返回值含义**：
| 返回值 | 含义 | 后续操作 |
|--------|------|----------|
| 0 | 无任何变化 | 丢弃这个输入 |
| 1 | 仅执行计数变化 | 可能保存（取决于策略） |
| 2 | 发现新边 | 保存到队列 |

### 3.3 count_bits() - 统计覆盖位数

```c
// afl-fuzz.c 第975行
static u32 count_bits(u8* mem) {
    // 使用位计数算法统计 bitmap 中的非零位
    // 用于状态屏幕显示当前覆盖率
}
```

---

## 四、覆盖率驱动的反馈循环

```
┌───────────────────────────────────────────────────────────┐
│                     AFL 主循环                            │
└───────────────────────────────────────────────────────────┘
                            │
                            ▼
┌───────────────────────────────────────────────────────────┐
│ 1. 从队列选择种子                                         │
│    current_entry = queue[n]                               │
└───────────────────────────────────────────────────────────┘
                            │
                            ▼
┌───────────────────────────────────────────────────────────┐
│ 2. 变异种子产生新输入                                     │
│    mutate(current_entry) → new_input                      │
└───────────────────────────────────────────────────────────┘
                            │
                            ▼
┌───────────────────────────────────────────────────────────┐
│ 3. 执行目标程序                                           │
│    memset(trace_bits, 0, MAP_SIZE);  // 清空             │
│    run_target(new_input);             // 执行             │
│    // 子进程执行时会更新 trace_bits                       │
└───────────────────────────────────────────────────────────┘
                            │
                            ▼
┌───────────────────────────────────────────────────────────┐
│ 4. 检查覆盖率变化                                         │
│    result = has_new_bits(virgin_bits);                    │
└───────────────────────────────────────────────────────────┘
                            │
              ┌─────────────┼─────────────┐
              │             │             │
              ▼             ▼             ▼
         result=0      result=1      result=2
        (无变化)      (计数变化)     (新边!)
              │             │             │
              ▼             ▼             ▼
           丢弃        可能保存      加入队列
              │             │             │
              └─────────────┴─────────────┘
                            │
                            ▼
                      继续下一轮
```

---

## 五、插桩代码分析

### 5.1 Trampoline 代码（64位）

```asm
# afl-as.h 中的 trampoline_fmt_64

.align 4

# 保存寄存器
leaq -(128+24)(%rsp), %rsp
movq %rdx,  0(%rsp)
movq %rcx,  8(%rsp)
movq %rax, 16(%rsp)

# 传递当前基本块 ID
movq $0x<随机ID>, %rcx

# 调用日志函数
call __afl_maybe_log

# 恢复寄存器
movq 16(%rsp), %rax
movq  8(%rsp), %rcx
movq  0(%rsp), %rdx
leaq (128+24)(%rsp), %rsp
```

### 5.2 __afl_maybe_log 核心逻辑

```asm
__afl_store:
    # cur_loc 在 rcx 中
    # 计算边 ID: cur_loc XOR prev_loc
    xorq __afl_prev_loc(%rip), %rcx
    
    # 更新 prev_loc = cur_loc >> 1
    movq %rcx, __afl_prev_loc(%rip)
    shrq $1, %rcx
    
    # 增加边的执行计数
    incb (%rdx, %rcx, 1)  # trace_bits[edge_id]++
```

---

## 六、调试观察点

### 6.1 关键断点位置

| 函数 | 文件:行号 | 观察内容 |
|------|-----------|----------|
| `setup_shm` | afl-fuzz.c:1371 | 共享内存初始化 |
| `has_new_bits` | afl-fuzz.c:907 | 覆盖率变化检测 |
| `run_target` | afl-fuzz.c:2288 | 执行前后的 trace_bits |
| `save_if_interesting` | afl-fuzz.c:3600 | 新种子保存逻辑 |

### 6.2 关键变量

| 变量 | 类型 | 说明 |
|------|------|------|
| `trace_bits` | u8* | 共享内存 bitmap 指针 |
| `virgin_bits` | u8[65536] | 未覆盖区域记录 |
| `queued_paths` | u32 | 队列中的种子数量 |
| `total_execs` | u64 | 总执行次数 |
| `bitmap_changed` | u8 | bitmap 是否有变化 |
