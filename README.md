# scllqk-kebab — Linux 4.19.325 Kernel for SM8250 (OnePlus 8T / 9R)

面向 OnePlus 8T / 9R 的 4.19.325 内核，基于 [Mystic Kernel](https://github.com/myzanori/Mystic-Kernel)，集成 BakaSU 与 SUSFS，并包含相机、调度和存储方面的设备修复。

| 项 | 值 |
| --- | --- |
| `uname -r` | `4.19.325-perf-kebab-scllqk+` |
| 设备 | OnePlus 8T (`kebab` / KB2001)、9R (`lemonades` / LE2101)、8 / 8 Pro (`instantnoodle` / `instantnoodlep`) |
| Root | BakaSU main `7752a11d`，内核版本码 **35299**（uapi 6） |
| 隐藏 | SUSFS **v2.4.0**（4.19 适配：readdir / statfs / exec / avc） |
| 基础 | Linux 4.19.325（CAF sm8250 / Kona，GPL-2.0） |

## 特性

- **驱动结构**：保留 `CONFIG_MODVERSIONS=y`，音频、相机、传感器、modem 内置；WLAN (`qcacld-3.0`) 独立模块，避免早期 cnss 固件超时。
- **相机 PM8008**：修正 16 位寄存器地址导致的 `-EOVERFLOW`，8 个摄像头与三路闪光灯正常。
- **调度/存储**：schedutil 升频 500us、降频 2–4ms；UFS `nr_requests=128`、`read_ahead_kb=512`，关闭 `add_random` 与 `iostats`。
- **Root/隐藏**：BakaSU 35299 + SUSFS v2.4.0，支持隐藏路径、挂载与属性伪装。

## 分支

| 分支 | 内容 |
| --- | --- |
| `main` | 当前主线：BakaSU 35299 + SUSFS 2.4.0 |
| `feat/bakasu-35299-susfs-240` | 上述改动的开发分支 |
| `fix/bpf-pseudo-call-jit` | BPF 子程序调用固定 4 条指令，修 JIT 两趟长度不一致导致的硬挂死 |
| `fix/uid-perf-kthread` | `uid_sys_stats` 改用 `kthread_run`，消除开机 hung_task 误报 |
| `rebuild-v1.0.61` | 旧版重建基线 |
| `backup-main-pre-65.7-20261124` | 升级 65.7 前的主线备份 |

## 发布

**`scllqk-kebab-v1.0.65.7`**（OOS）

| 资产 | 大小 | SHA256 |
| --- | --- | --- |
| `scllqk-kebab_OOS_v1.0.65.7.zip` | 26,299,679 B | `da162ac8e3a45d44704b39afc2ab895f79890554a4ff140c94531ff9b8b4fb52` |
| `scllqk-kebab_OOS_v1.0.65.7_boot.img` | 100,663,296 B | `9a470d5435aad60c8cd6ddd8e56dc80442b79a0d515e52bb9b8e2862e38567b4` |
| `scllqk-kebab_OOS_v1.0.65.7.sha256` | 199 B | — |

- boot.img 保留原厂 AVB footer 并补齐到 96MB。
- 卡刷包写入 boot 分区，并把 WLAN 与调参模块安装到 `/data/adb/modules/mystic_wlan/`。

## 刷入

AnyKernel3：

1. 下载 `scllqk-kebab_OOS_v1.0.65.7.zip`；
2. BakaSU / KernelSU 管理器「模块 → 从存储安装」，或 TWRP / OrangeFox 直接刷入；
3. 重启，首次开机自动加载 WLAN 与调参。

Fastboot：

```bash
adb reboot bootloader
fastboot flash boot scllqk-kebab_OOS_v1.0.65.7_boot.img
fastboot reboot
```

## 构建

- CI：`.github/workflows/build-kernel.yml`（构建）、`build-verify.yml`（校验）
- 本地工具：`build_tools/`
  - `build_anykernel.sh` / `anykernel.sh` — 生成 AnyKernel3 卡刷包
  - `repack-boot.py` — 用原厂 boot 的 DTB/ramdisk 重打包，保留 AVB footer
  - `mystic-tune.sh` — schedutil / UFS 调参
  - `oplus_env_a14.sh` — OOS 环境准备

## 验证状态

- 内核版本 `4.19.325-perf-kebab-scllqk+`，BakaSU root 正常（`uid=0`）
- SUSFS v2.4.0 功能正常
- 8 个摄像头设备与三路闪光灯工作正常
- WiFi `wlan0` 连接稳定

## 致谢

- [myzanori/Mystic-Kernel](https://github.com/myzanori/Mystic-Kernel) — 基础内核与设备支持
- [Baka-SU/BakaSU](https://github.com/Baka-SU/BakaSU) — 内核侧 root
- [simonpunk/susfs4ksu](https://gitlab.com/simonpunk/susfs4ksu) — SUSFS
- osm0sis — AnyKernel3
