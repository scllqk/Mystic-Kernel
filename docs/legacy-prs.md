# Legacy pull requests (migrated from public fork)

These pull requests existed on the old public fork and are preserved here as text after migrating to a private repository. Branches and commits are intact in this repo.

## PR #1: misc: uid_sys_stats: 用 kthread_run 启动 uid_perf 工作线程（消除开机 hung_task 误报）

- State: closed (merged 2026-12-01T11:38:42Z)
- Head: `fix/uid-perf-kthread` -> `main`

## 现象

每次开机约 2 分钟起，`khungtaskd` 每 61 秒报一轮，每轮 2 条：

```
[  122.507597] hung_task_enhance: INFO: task uid_add_thread:19 blocked for more than 60 seconds.
[  122.508204] hung_task_enhance: INFO: task uid_remove_thre:20 blocked for more than 60 seconds.
[  183.947352] hung_task_enhance: INFO: task uid_add_thread:19 blocked for more than 60 seconds.
[  183.947488] hung_task_enhance: INFO: task uid_remove_thre:20 blocked for more than 60 seconds.
```

调用栈：

```
__switch_to+0x114
__schedule+0x9dc
schedule_preempt_disabled+0x7c
kthread+0x114
ret_from_fork+0x10
```

## 根因

`drivers/misc/uid_sys_stats.c:1224` 用的是 `kthread_create()`：

```c
uid_perf_add_thread    = kthread_create(__uid_perf_add_work,    NULL, "uid_add_thread");
uid_perf_remove_thread = kthread_create(__uid_perf_remove_work, NULL, "uid_remove_thread");
```

`kthread_create()` 只创建不启动，线程停在 `kthread()` 的
`__set_current_state(TASK_UNINTERRUPTIBLE); schedule_preempt_disabled();` 等第一次
`wake_up_process()`。而唯一的唤醒点在 `uid_perf_work_add()`：

```c
static bool uid_perf_enable;              // 默认 false
if (!uid_perf_enable && !force) return;   // 直接返回，没人唤醒
```

所以开机后这两个线程一直停在创建门，`state == TASK_UNINTERRUPTIBLE`，
`kernel/hung_task.c:217` 的精确判等命中，每 60 秒报一次。

默认 `hung_task_warnings=10`，每轮消耗 2 条，跑完 5 轮（约 366 秒）后永久静默 ——
这也是为什么运行久了 `dmesg` 里反而查不到，容易误判成「已经好了」。

## 修复

- `kthread_create()` → `kthread_run()`（= create + `wake_up_process`），线程创建后立即进入
  工作循环，空转时 `set_current_state(TASK_INTERRUPTIBLE); freezable_schedule();`，
  不再命中 hung_task 的判据；
- 补 `#include <linux/kthread.h>`（`kthread_run` 是宏，原先只是间接引入）；
- 创建失败用 `IS_ERR/PTR_ERR` 处理并把指针置 NULL；
- 四处 `wake_up_process()` 改走 `uid_perf_kick()` 统一判空，避免创建失败后空指针。

功能语义不变：线程仍然按需唤醒、行为一致。



### Comment by @scllqk

编译校验已通过：run [46622241252](https://github.com/scllqk/Mystic-Kernel/actions/runs/46622241252)（分支 `fix/uid-perf-kthread`，目标 oos，12/12 步骤 success，耗时约 52 分钟）。

产物 `Mystic_65.7_OOS.zip`（AnyKernel3，25 MB）里的 Image 已确认带本补丁：

```
Linux version 4.19.325-perf-Mystic-Kona-myzanori-OOS-v1.0.65.7+ (runner@runnervm9f4oe) #1 SMP PREEMPT Tue Dec 1 10:02:00 UTC 2026
strings Image | grep "failed to create uid_add_thread" → 命中
```

待刷机后在真机确认：开机 3 分钟内 `dmesg | grep -cE "uid_add_thread|uid_remove_thre"` 应为 0，且 `/proc/19/status`、`/proc/20/status` 不再是 D。

## PR #2: arm64: bpf: 子程序调用固定用 4 条指令发射地址（修 JIT 两趟长度不一致导致的硬挂死）

- State: open
- Head: `fix/bpf-pseudo-call-jit` -> `main`

## 现象

stackplz（4.19 移植版）用了 `__noinline` 子程序后，程序能通过验证、也能挂载成功，
但**只要真的有事件进来就整机静默硬挂死**，`/sys/fs/pstore/` 里没有 panic 记录
（说明不是 BUG/oops，而是执行到了错误的指令流）。同样功能改成全内联就不会挂。

## 根因

`kernel/bpf/verifier.c:11396` 的 `jit_subprogs()` 会在 JIT 第一趟之后，把所有
`BPF_PSEUDO_CALL` 的 `imm` 从"相对指令偏移"改写成"真实子程序地址"：

```c
insn->imm = BPF_CAST_CALL(func[subprog]->bpf_func) - __bpf_call_base;
```

然后重跑第二趟（`extra_pass`）。

而 `arch/arm64/net/bpf_jit_comp.c` 的 CALL 发射是变长的：

```c
const u64 func = (u64)__bpf_call_base + imm;
if (ctx->prog->is_func)
    emit_addr_mov_i64(tmp, func, ctx);   /* 固定 4 条 */
else
    emit_a64_mov_i64(tmp, func, ctx);    /* 1~4 条，按地址优化 */
```

第一趟（fake pass）用**垃圾地址**发射出 N 条指令，并据此算出 `ctx->offset[]`
和镜像大小；第二趟地址变成真实值，发射出 M 条（M ≠ N），其后所有指令整体错位，
分支/跳转全部落到指令中间 —— 执行垃圾数据，整机静默挂死。

## 修法

对 `BPF_PSEUDO_CALL` 一律使用固定 4 条指令的 `emit_addr_mov_i64()`，两趟长度一致，
`ctx->offset[]` 在第一趟算出的值继续有效。helper 调用地址固定，保留变长优化。

```c
if (insn->src_reg == BPF_PSEUDO_CALL || ctx->prog->is_func)
    emit_addr_mov_i64(tmp, func, ctx);
else
    emit_a64_mov_i64(tmp, func, ctx);
```

## 验证

编译：`Build Verify (oos)` 工作流。刷机后需要复测：带 `__noinline` 子程序的 eBPF
程序（stackplz）在有事件流入时不再挂死。

