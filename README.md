# scllqk-kebab — Linux 4.19.325 Kernel for SM8250 (OnePlus 8T / 9R)

**Maintainer:** scllqk  
**Kernel Base:** Linux 4.19.325 (CAF sm8250 / Kona)  
**Supported Devices:** OnePlus 8T (`kebab` / `KB2001`), OnePlus 9R (`lemonades` / `LE2101`), OnePlus 8 / 8 Pro (`instantnoodle` / `instantnoodlep`)  
**Root & Stealth:** BakaSU (KSU version 35299) + SUSFS v2.4.0 + NoMount v2.2.0  
**Based on:** [Mystic Kernel](https://github.com/myzanori/Mystic-Kernel) by myzanori (GPL-2.0)

`uname -r` → `4.19.325-perf-kebab-scllqk`

---

## Architecture & Engineering Highlights

### 1. Driver Architecture: Built-in Core + Modular WLAN
- **Preserved `CONFIG_MODVERSIONS=y`**: Prevents rogue out-of-tree vendor modules (built for older 4.19.157 stock kernels) from loading with mismatched struct offsets, which prevents spinning boot logo hangs.
- **Built-in Subsystems**: Audio (`adsp`, `q6_dlkm`), camera, sensors, and modem drivers are built directly into the kernel (`=y`), ensuring instant probe and zero ABI mismatch across different ROM vendor partitions.
- **Modular WLAN (`qcacld-3.0`)**: Compiled as a standalone module against the exact 4.19.325 kernel headers and loaded at boot via KernelSU helper module (`/data/adb/modules/mystic_wlan/`), avoiding early `cnss` firmware timeout before `/vendor` is mounted.

### 2. Camera PM8008 Driver Overflow Fix
- **Root Cause**: The device tree defines PM8008 regulators with 16-bit register addresses (`reg = <0x4000>`). The stock CAF driver called `of_property_read_u32` (requiring $\ge 4$ bytes), returning `-EOVERFLOW` (-75) and failing the probe of all 7 camera power regulators.
- **Resolution**: Implemented `of_property_read_u16` with a graceful `u32` fallback in `drivers/regulator/qcom_pm8008-regulator.c`.
- **Initialization Order**: Unified `pm8008_chip_driver` and `pm8008_regulator_driver` under `subsys_initcall` to guarantee that all camera power rails are active before camera sensor probes occur.
- **Result**: All 8 camera devices (IMX586 48MP main, IMX481 ultra-wide, IMX471 selfie, GC5035 macro, monochrome sensor) and triple-LED flashlight/torch function reliably.

### 3. Jitter, Schedutil & Storage Tuning
- **Schedutil Frequency Transition Tuning**:
  - Little Cores (0–3): `up_rate_limit_us=500`, `down_rate_limit_us=2000`
  - Big Cores (4–6): `up_rate_limit_us=500`, `down_rate_limit_us=2000`
  - Prime Core (7): `up_rate_limit_us=500`, `down_rate_limit_us=4000`
  - *Prevents rapid frequency ping-ponging, eliminating micro-stutters during UI scrolling while retaining instant ramp-up responsiveness.*
- **UFS Latency & Throughput Optimizations**:
  - `nr_requests=128`, `read_ahead_kb=512`
  - Disabled entropy overhead on storage devices (`add_random=0`) and I/O accounting overhead (`iostats=0`).
- **Automated Service**: Integrated into `/data/adb/modules/mystic_wlan/service.sh`, applied automatically post-boot.

---

## Release Artifacts

All release files are built into `release_out/`:

| Artifact | Description |
| :--- | :--- |
| **`scllqk-kebab_OOS_v1.0.65.7.zip`** | **Recommended for OxygenOS 11–14.** Flashable via KernelSU/BakaSU manager, TWRP or OrangeFox. Writes the boot partition and installs the WLAN + tuning module to `/data/adb/modules/mystic_wlan/`. |
| `scllqk-kebab_COS_v1.0.65.7.zip` | ColorOS 15–17 variant. |
| `scllqk-kebab_AOSP_v1.0.65.7.zip` | AOSP / custom ROM variant. |

---

## Installation Instructions

### Option 1: AnyKernel3 (Recommended)
1. Download `scllqk-kebab_OOS_v1.0.65.7.zip`.
2. Flash via:
   - **BakaSU / KernelSU App**: Modules tab -> Install from storage -> Select zip.
   - **TWRP / OrangeFox**: Install -> Select zip -> Swipe to confirm.
3. Reboot system. WiFi and runtime tuning will initialize automatically on first boot.

### Option 2: Fastboot
```bash
adb reboot bootloader
fastboot flash boot <repacked-boot.img>
fastboot reboot
```

Use `build_tools/repack-boot.py <stock_boot.img> <Image> <out.img>` to build a boot image that keeps the stock DTB/ramdisk.

---

## Verification & Subsystem Status

- **Kernel Version**: `4.19.325-perf-kebab-scllqk`
- **BakaSU**: kernel version code `35299` (matches BakaSU main `7752a11d`)
- **SUSFS**: `v2.4.0`
- **Camera Subsystem**: 8 camera devices detected in `dumpsys media.camera`. Physical sensors (`IMX586`, `IMX481`, `IMX471`, `GC5035`) probe and stream without frame drops.
- **Torch / Flashlight**: All 3 LED channels (`led:torch_0`, `led:torch_1`, `led:torch_2`) fully operational.
- **WiFi**: `wlan0` active, 5GHz connection stable, 0% packet loss.
- **Root & Stealth**: BakaSU root active (`uid=0`), SUSFS v2.4.0 features active.

---

## Credits

- [myzanori/Mystic-Kernel](https://github.com/myzanori/Mystic-Kernel) — base kernel and device support
- [Baka-SU/BakaSU](https://github.com/Baka-SU/BakaSU) — kernel-side root
- [simonpunk/susfs4ksu](https://gitlab.com/simonpunk/susfs4ksu) — SUSFS
- osm0sis — AnyKernel3
