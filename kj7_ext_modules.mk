# SPDX-License-Identifier: Apache-2.0
ifeq ($(KJ7_BUILD_EXT_MODULES_FROM_SOURCE),true)

ifeq ($(strip $(KJ7_MODULES_KERNEL_SOURCE)),)
$(error KJ7_MODULES_KERNEL_SOURCE must name the matching kernel source)
endif
ifeq ($(strip $(KJ7_MODULES_KERNEL_OUT)),)
$(error KJ7_MODULES_KERNEL_OUT must name the matching built kernel output)
endif

KJ7_EXT_MOD_OUT := $(PRODUCT_OUT)/obj/KJ7_EXT_MODULES
KJ7_EXT_MOD_STAMP := $(KJ7_EXT_MOD_OUT)/.built.stamp
KJ7_EXT_MOD_NAMES := \
    nt37703a_fhdp_dsi_vdo_dsc_tm_tm_120hz_kj7.ko \
    rm69220_fhdp_dsi_vdo_dsc_csot_csot_120hz_kj7.ko \
    st21nfc.ko \
    gt9916_common.ko \
    focaltech_ft3683g.ko \
    flashlights-aw36515.ko \
    elliptic-ultrasound.ko
KJ7_EXT_MOD_TARGETS := $(addprefix $(KJ7_EXT_MOD_OUT)/,$(KJ7_EXT_MOD_NAMES))
KJ7_EXT_MOD_SRCS := $(shell find \
    $(addprefix $(KJ7_MODULES_ROOT)/,\
        drivers/gpu/drm/panel/kj7 \
        drivers/nfc/st21nfc \
        drivers/input/touchscreen/gt9916_common \
        drivers/input/touchscreen/focaltech_ft3683g \
        drivers/misc/mediatek/flashlight/aw36515 \
        sound/soc/mediatek/ultrasound/elliptic) \
    -type f \( -name '*.c' -o -name '*.h' -o -name Kbuild -o -name Makefile \)) \
    $(addprefix $(KJ7_MODULES_ROOT)/,\
        Kbuild.kj7 \
        kj7_ext_modules.mk \
        scripts/build_kj7_modules.sh \
        include/linux/tran_ts.h)
KJ7_EXT_MOD_KERNEL_INPUTS := $(addprefix $(KJ7_MODULES_KERNEL_OUT)/,\
    .config Module.symvers include/config/auto.conf \
    include/config/kernel.release include/generated/autoconf.h)

$(KJ7_EXT_MOD_STAMP): PRIVATE_MODULE_ROOT := $(KJ7_MODULES_ROOT)
$(KJ7_EXT_MOD_STAMP): PRIVATE_KERNEL_SOURCE := $(KJ7_MODULES_KERNEL_SOURCE)
$(KJ7_EXT_MOD_STAMP): PRIVATE_KERNEL_OUT := $(KJ7_MODULES_KERNEL_OUT)
$(KJ7_EXT_MOD_STAMP): PRIVATE_CLANG_BIN := $(KJ7_MODULES_CLANG_BIN)
$(KJ7_EXT_MOD_STAMP): PRIVATE_EXTRA_SYMVERS := $(KJ7_MODULES_EXTRA_SYMVERS)
$(KJ7_EXT_MOD_STAMP): PRIVATE_MODULE_OUT := $(KJ7_EXT_MOD_OUT)
$(KJ7_EXT_MOD_STAMP): $(KJ7_EXT_MOD_SRCS) $(KJ7_EXT_MOD_KERNEL_INPUTS) $(KJ7_MODULES_EXTRA_SYMVERS)
	$(hide) bash $(PRIVATE_MODULE_ROOT)/scripts/build_kj7_modules.sh \
	    --kernel-src "$(PRIVATE_KERNEL_SOURCE)" \
	    --kernel-out "$(PRIVATE_KERNEL_OUT)" \
	    --output "$(PRIVATE_MODULE_OUT)" \
	    $(if $(PRIVATE_CLANG_BIN),--clang-bin "$(PRIVATE_CLANG_BIN)") \
	    $(foreach symvers,$(PRIVATE_EXTRA_SYMVERS),--extra-symbols "$(symvers)")
	$(hide) touch $@

$(KJ7_EXT_MOD_TARGETS): $(KJ7_EXT_MOD_STAMP)
	$(hide) test -s $@ || { echo "Missing module $@; remove $(KJ7_EXT_MOD_STAMP) and rebuild" >&2; exit 1; }

endif
