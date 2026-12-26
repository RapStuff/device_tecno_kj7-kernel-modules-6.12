# TECNO KJ7 6.12 Kernel Modules

Unified out-of-tree kernel module repository for the **TECNO Spark 20 Pro+
(`KJ7` / `MT6789`)** on Linux **6.12** (`android16-6.12` /
`6.12.121-RoryKernel`), branch **`lineage-24.0-6.12`**.

Check out this repository at `kernel/tecno/kj7-modules`. It is separated from
`RapStuff/android_kernel_tecno_mt6789` (`lineage-24.0-6.12`) so the kernel
repository stays a pure GKI 6.12 tree.

## Repository Contents

### 1. KJ7 Board Modules

Built via Kbuild (`Kbuild.kj7` / `scripts/build_kj7_modules.sh`) from standard
Linux kernel paths:

| Selection | Path | Output | Source status |
| --- | --- | --- | --- |
| `panel-nt37703a` | `drivers/gpu/drm/panel/kj7/` | `nt37703a_fhdp_dsi_vdo_dsc_tm_tm_120hz_kj7.ko` | Reconstructed KJ7 panel driver |
| `panel-rm69220` | `drivers/gpu/drm/panel/kj7/` | `rm69220_fhdp_dsi_vdo_dsc_csot_csot_120hz_kj7.ko` | Reconstructed KJ7 panel driver |
| `nfc` | `drivers/nfc/st21nfc/` | `st21nfc.ko` | ST21 NFC source with KJ7 integration |
| `touch` | `drivers/input/touchscreen/gt9916_common/` | `gt9916_common.ko` | Goodix GT9916 source with KJ7 integration |
| `touch-ft3683g` | `drivers/input/touchscreen/focaltech_ft3683g/` | `focaltech_ft3683g.ko` | FocalTech FT3683G SPI-V2 source with KJ7 integration |
| `flashlight` | `drivers/misc/mediatek/flashlight/aw36515/` | `flashlights-aw36515.ko` | Awinic AW36515 dual-channel flash driver for 6.12 |
| `elliptic` | `sound/soc/mediatek/ultrasound/elliptic/` | `elliptic-ultrasound.ko` | Elliptic Labs ultrasound proximity driver for 6.12 |

The panel drivers target the 6.12 MediaTek DRM ABI (`mtk_panel_ext.h` with
`CONFIG_USDM_PANEL_BIG_LOCK` no-op lock hooks, `CUSTOMER_USE_SIMPLE_API=1`
`set_lcm_backlight_cmdq`, and `mtk_panel_ext_param_get`), alongside Linux 6.12
ports of `gt9916_common`, `focaltech_ft3683g`, `st21nfc`,
`flashlights-aw36515`, and `elliptic-ultrasound`.

### 2. MediaTek 6.12 Out-of-Tree Modules & Kleaf Rules

Separated from `RapStuff/android_kernel_tecno_mt6789` (`lineage-24.0-6.12`) and
laid out directly at the repository root (no nested `kernel_device_modules-6.12/`
folder). Mount or symlink this repository root as `kernel_device_modules-6.12`
when building with Kleaf (`mgk_64_k612`, `MODE=ack`):

- Root (`arch/`, `drivers/`, `sound/`, `include/`, `BUILD.bazel`, `Kbuild`,
  `Makefile`) - MediaTek MT6789 6.12 device modules (including `mtk-socinfo`
  `/proc/cpuinfo` `Hardware` vendor hook, display/DRM, audio, charging/battery,
  TEE, modem, and camera host/EEPROM drivers).
- `vendor/mediatek/kernel_modules/` - MediaTek connectivity (WMT/WLAN/BT/GPS/FM),
  Mali GPU, `mtkcam`, and `met_drv_v3` modules.
- `build/bazel_mgk_rules/` - MediaTek Kleaf Bazel rules shimmed for ACK 6.12
  (`ack` mode).

## Building KJ7 Board Modules

Use the exact arm64 kernel source, configuration, LLVM toolchain, and built
output corresponding to the target kernel. The output must contain `.config`,
generated headers, and the original `Module.symvers`. `modules_prepare` alone
does not supply the symbol versions needed for a modversions-enabled kernel.

```bash
kernel/tecno/kj7-modules/scripts/build_kj7_modules.sh \
    --kernel-src /path/to/kernel/source \
    --kernel-out /path/to/kernel/output \
    --clang-bin /path/to/matching/clang/bin \
    --extra-symbols /path/to/vendor/bsp/Module.symvers \
    --output /path/to/output/kj7-modules
```

`--extra-symbols` can be repeated for separately built BSP providers. Omit it
only when the kernel's `Module.symvers` already contains every required export.
The build reports unresolved symbols rather than deriving CRCs from prebuilt
modules.

All seven board modules are built by default. For a smaller selection, pass for
example `--modules 'nfc touch'` or `--modules panel-nt37703a`. Use a separate
output directory for each kernel and selection: only selected modules are
copied, and previous outputs are not removed. Build objects use a temporary
directory so driver sources remain clean.

For a BSP-native Kbuild invocation, use `Kbuild.kj7` with `scripts/build_kj7_modules.sh`
or pass `KERNEL_SRC`, `O`, `ARCH`, `LLVM`, `KBUILD_EXTRA_SYMBOLS`, and
`KJ7_MODULES` to the kernel build.

## Android Integration

When `KJ7_BUILD_EXT_MODULES_FROM_SOURCE := true`, `kj7_ext_modules.mk` builds
all seven board module outputs using `scripts/build_kj7_modules.sh` and places
them under `$(PRODUCT_OUT)/obj/KJ7_EXT_MODULES`:

```make
KJ7_BUILD_EXT_MODULES_FROM_SOURCE := true
KJ7_MODULES_KERNEL_SOURCE := path/to/kernel/source
KJ7_MODULES_KERNEL_OUT := path/to/kernel/output
KJ7_MODULES_CLANG_BIN := path/to/matching/clang/bin
KJ7_MODULES_EXTRA_SYMVERS := path/to/vendor/bsp/Module.symvers
```

`KJ7_MODULES_EXTRA_SYMVERS` accepts a space-separated list of files. Source
builds remain opt-in; prebuilt modules are packaged from
`device/tecno/kj7-kernel` (`lineage-24.0-6.12`).

## Companion Repositories (Linux 6.12)

Path | Repository | Branch
----:|:-----------|:------
`device/tecno/kj7` | `RapStuff/android_device_tecno_kj7` | `Shinkai-6.12`
`device/tecno/kj7-kernel` | `RapStuff/android_device_tecno_kj7-kernel` | `lineage-24.0-6.12`
`vendor/tecno/kj7` | `RapStuff/android_vendor_tecno_kj7` | `lineage-24.0-6.12`
`kernel/tecno/mt6789` | `RapStuff/android_kernel_tecno_mt6789` | `lineage-24.0-6.12`
`kernel/tecno/kj7-modules` | `RapStuff/device_tecno_kj7-kernel-modules-6.12` | `lineage-24.0-6.12`

## Licensing

Driver licenses and copyright notices are retained in their source files.
Goodix files declare GPL version 2 or later; ST21 files declare GPL-2.0-only;
the reconstructed panel files and local interface headers declare GPL-2.0. The
full GPL version 2 text is provided in [`COPYING`](COPYING).

Android makefiles and Bazel rules use the Apache License, Version 2.0, with the
full text in [`LICENSES/Apache-2.0.txt`](LICENSES/Apache-2.0.txt).
