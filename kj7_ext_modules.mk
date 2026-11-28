# SPDX-License-Identifier: Apache-2.0
# Out-of-tree source build integration for KJ7 Stage 1 board modules.

ifeq ($(KJ7_BUILD_EXT_MODULES_FROM_SOURCE),true)

KJ7_EXT_MOD_ROOT := $(TARGET_KERNEL_EXT_MODULE_ROOT)
KJ7_EXT_MOD_OUT := $(PRODUCT_OUT)/obj/KJ7_EXT_MODULES
KJ7_EXT_MOD_WORK := $(PRODUCT_OUT)/obj/KJ7_EXT_MODULES_WORK
KJ7_EXT_MOD_STAMP := $(KJ7_EXT_MOD_OUT)/.built.stamp

KJ7_EXT_MOD_SRCS := \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/Kbuild) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/Makefile) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/scripts/*) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/include/drm/*.h) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/include/linux/*.h) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/include/linux/soc/mediatek/*.h) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/display/mtk_drm_panels/*.[ch]) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/display/mtk_drm_panels/Kbuild) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/nfc/st21nfc/*.[ch]) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/nfc/st21nfc/Kbuild) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/touchscreen/gt9916_common/*.[ch]) \
	$(wildcard $(KJ7_EXT_MOD_ROOT)/touchscreen/gt9916_common/Kbuild)

$(KJ7_EXT_MOD_STAMP): $(KJ7_EXT_MOD_SRCS)
	@echo "Building KJ7 external kernel modules from source"
	$(hide) /bin/bash $(KJ7_EXT_MOD_ROOT)/scripts/build_kj7_modules.sh \
		"$(TARGET_KERNEL_SOURCE)" \
		"$(TARGET_KERNEL_CONFIG)" \
		"$(KJ7_EXT_MOD_ROOT)" \
		"device/tecno/TECNO-KJ7-kernel/modules/vendor_ramdisk" \
		"$(KJ7_EXT_MOD_WORK)" \
		"$(KJ7_EXT_MOD_OUT)" \
		"out_gki510"
	$(hide) touch $@

KJ7_EXT_MOD_TARGETS := $(addprefix $(KJ7_EXT_MOD_OUT)/,$(KJ7_SRCMOD_KO_NAMES))

$(KJ7_EXT_MOD_TARGETS): $(KJ7_EXT_MOD_STAMP)
	$(hide) touch $@

endif
