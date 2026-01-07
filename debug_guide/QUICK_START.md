# AFL 覆盖率统计模块 - 快速启动指南

## 🚀 快速开始

由于你在 **Windows** 上，需要先配置 Linux 环境。

### 方式一：使用 WSL2（推荐）

```powershell
# 1. 在 PowerShell (管理员) 中安装 WSL
wsl --install -d Ubuntu-22.04

# 2. 重启后设置用户名密码

# 3. 在 WSL 中执行
cd /mnt/f/project/AFL
sudo apt update && sudo apt install -y build-essential gcc clang
make clean && make

# 4. 运行调试脚本
cd debug_guide
chmod +x run_debug.sh
./run_debug.sh build    # 编译
./run_debug.sh showmap  # 观察覆盖率
./run_debug.sh fuzz     # 启动 fuzzing
```

### 方式二：使用 Docker

```powershell
# 1. 安装 Docker Desktop

# 2. 运行 Ubuntu 容器
docker run -it -v F:\project\AFL:/afl ubuntu:22.04

# 3. 在容器中
apt update && apt install -y build-essential gcc
cd /afl
make clean && make
```

---

## 📁 文件说明

| 文件 | 说明 |
|------|------|
| `README_SETUP.md` | 完整环境搭建指南 |
| `COVERAGE_PRINCIPLE.md` | 覆盖率统计核心原理 |
| `DEBUG_STEPS.md` | 详细调试步骤 |
| `test_program.c` | 极简测试程序 |
| `coverage_debug_patch.c` | 调试日志补丁代码 |
| `run_debug.sh` | 自动化调试脚本 |

---

## 🔍 调试三步走

### Step 1: 观察覆盖率差异

```bash
echo "test" | ./afl-showmap -m none -o /dev/stdout ./debug_guide/test_coverage
echo "ABCD" | ./afl-showmap -m none -o /dev/stdout ./debug_guide/test_coverage
```

**预期**：不同输入产生不同的覆盖（不同的边ID）

### Step 2: GDB 断点调试

```bash
gdb ./afl-fuzz
(gdb) break has_new_bits
(gdb) run -i debug_guide/input -o debug_guide/output -- ./debug_guide/test_coverage
# 断点命中后查看
(gdb) print trace_bits[0]@16
(gdb) print virgin_bits[0]@16
```

### Step 3: 效果复现

修改 `has_new_bits()` 函数返回值，观察 fuzzing 行为变化：
- `return 0`: 不会发现新路径
- `return 2`: 队列快速膨胀

---

## 📝 调试记录模板

```markdown
## 调试记录

### 1. 断点信息
- 断点位置: afl-fuzz.c:907 (has_new_bits)
- 输入内容: "ABCD"

### 2. 变量值
- trace_bits 前16字节: [截图]
- virgin_bits 前16字节: [截图]
- has_new_bits 返回值: 2 (新边)

### 3. 覆盖率变化
- 执行前边数: N
- 执行后边数: N+3

### 4. 截图
[插入 GDB/终端截图]
```

---

## ❓ 常见问题

**Q: core_pattern 需要修改？**
```bash
echo core | sudo tee /proc/sys/kernel/core_pattern
```

**Q: 编译失败提示 x86 code?**
```bash
AFL_NO_X86=1 make
```

**Q: 如何查看 afl-fuzz 的详细输出？**
```bash
AFL_DEBUG=1 ./afl-fuzz ...
```
