# AFL 覆盖率统计模块调试记录

## 调试环境

- **平台**: Docker (Ubuntu 22.04)
- **AFL 版本**: 2.57b
- **测试程序**: test_program.c（包含7个条件分支）
- **调试工具**: GDB, afl-showmap

---

## 一、afl-showmap 覆盖率观察

### 1.1 不同输入的覆盖率对比

| 输入 | 触发的分支 | 覆盖边数 | 特有边 ID |
|------|------------|----------|-----------|
| "test" | 默认路径 | 9 | 021604, 025004, 061521 |
| "ABCD" | Branch 2,3,4,5 | 9 | 017595, 058554, 059886 |
| "XY00" | Branch 6,7 | 10 | 000352, 005749, 018783 |

### 1.2 输出示例

```
# 输入 "test"
echo "test" | ./afl-showmap -m none -o /dev/stdout ./test_coverage

输出：
021604:1  # 边 21604 执行 1 次
022098:1
025004:1
032572:1
040665:1
053739:1
055209:1
057174:1
061521:1
[+] Captured 9 tuples
```

---

## 二、GDB 断点调试记录

### 2.1 断点位置

| 断点 | 文件:行号 | 功能 |
|------|-----------|------|
| setup_shm | afl-showmap.c:152 | 初始化共享内存 |
| run_target | afl-showmap.c:250 | 执行目标程序 |

### 2.2 关键变量观察

#### setup_shm() 函数
```gdb
(gdb) break setup_shm
(gdb) run -m none -o /tmp/out.txt ./test_coverage < /tmp/input.txt

Breakpoint 1, setup_shm () at afl-showmap.c:152
152       shm_id = shmget(IPC_PRIVATE, MAP_SIZE, IPC_CREAT | IPC_EXCL | 0600);

(gdb) next
(gdb) print shm_id
$2 = 12                    # 共享内存 ID = 12

(gdb) next 4
(gdb) print trace_bits
$3 = (u8 *) 0x7f1aa0106000  # trace_bits 指向共享内存
```

#### run_target() 执行前后

```gdb
# 执行前：trace_bits 全为 0
(gdb) x/16bx trace_bits
0x7f1aa0106000: 0x00 0x00 0x00 0x00 0x00 0x00 0x00 0x00
0x7f1aa0106008: 0x00 0x00 0x00 0x00 0x00 0x00 0x00 0x00

# 执行 run_target() 后
(gdb) finish

# 执行后：查看已知边的值
(gdb) print trace_bits[21604]
$4 = 1 '\001'              # 边 21604 执行了 1 次 ✓

(gdb) print trace_bits[22098]
$5 = 1 '\001'              # 边 22098 执行了 1 次 ✓

(gdb) print trace_bits[17595]
$7 = 0 '\000'              # 边 17595 未执行（这是 ABCD 才触发的边）✓
```

---

## 三、AFL Fuzzing 运行记录

### 3.1 启动命令

```bash
export AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1
../afl-fuzz -i input -o output -- ./test_coverage
```

### 3.2 运行状态

```
┌─ process timing ─────────────────────────────────────┬─ overall results ─────┐
│        run time : 0 days, 0 hrs, 4 min, 41 sec       │  cycles done : 85     │
│   last new path : 0 days, 0 hrs, 4 min, 34 sec       │  total paths : 11     │
├─ map coverage ───────────────────────────────────────┴───────────────────────┤
│    map density : 0.04%                                                       │
├─ findings in depth ──────────────────────────────────────────────────────────┤
│ own finds : 6                                                                │
└──────────────────────────────────────────────────────────────────────────────┘
```

### 3.3 发现的新种子

| 文件名 | 来源 | 变异操作 | 内容 |
|--------|------|----------|------|
| id:000005 | seed1 | flip1 | test (去掉换行) |
| id:000006 | seed1 | arith8 | "Xest" (触发 Branch 6!) |
| id:000007 | seed2 | flip1 | 从 ABCD 变异 |

### 3.4 关键发现

**AFL 通过变异 "test" 发现了 "Xest"**：
- 变异操作：arith8（对第一个字节进行算术运算）
- 't'(0x74) - 28 = 'X'(0x58)
- 触发了新的分支 Branch 6
- 产生了新的边 ID：015659, 018783

---

## 四、核心数据结构验证

### 4.1 trace_bits（共享内存 bitmap）

- **大小**: 65536 字节 (64KB)
- **地址**: 0x7f1aa0106000（本次调试）
- **初始值**: 全 0
- **执行后**: 对应边的索引位置值 +1

### 4.2 覆盖率计算公式验证

```
edge_id = cur_loc XOR prev_loc
trace_bits[edge_id]++

例如：对于边 21604
- 某个基本块 A (cur_loc=X) 跳转到 B (prev_loc>>1=Y)
- edge_id = X XOR Y = 21604
- trace_bits[21604] = 1
```

---

## 五、调用栈

```
main()
├── setup_shm()          # 创建 64KB 共享内存
│   ├── shmget()         # 分配共享内存
│   ├── setenv()         # 设置 __AFL_SHM_ID 环境变量
│   └── shmat()          # 附加到 trace_bits
├── run_target()         # 执行目标程序
│   ├── fork()           # 创建子进程
│   ├── execv()          # 子进程执行被测程序
│   │   └── [被测程序执行]
│   │       └── [插桩代码写入 trace_bits]
│   └── waitpid()        # 等待子进程结束
└── write_results()      # 输出覆盖率结果
    └── 遍历 trace_bits 输出非零项
```

---

## 六、结论

1. **插桩机制**: AFL 在编译时通过 afl-gcc/afl-as 在每个基本块注入追踪代码
2. **覆盖率收集**: 使用共享内存（trace_bits）记录边的执行次数
3. **新覆盖判断**: 通过比较 trace_bits 和 virgin_bits 判断是否发现新路径
4. **反馈驱动**: 发现新覆盖的输入被保存到队列，用于后续变异
