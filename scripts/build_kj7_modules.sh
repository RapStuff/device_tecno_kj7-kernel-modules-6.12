#!/usr/bin/env bash
set -euo pipefail

TOP="${PWD}"
KERNEL_SRC="${1:?}"
KERNEL_CFG="${2:?}"
EXT_ROOT="${3:?}"
VENDOR_MOD_DIR="${4:?}"
WORK_DIR="${5:?}"
OUT_DIR="${6:?}"
PREBUILT_GKI_OUT="${7:-}"

case "${WORK_DIR}" in /*) ;; *) WORK_DIR="${TOP}/${WORK_DIR}" ;; esac
case "${OUT_DIR}" in /*) ;; *) OUT_DIR="${TOP}/${OUT_DIR}" ;; esac

CLANG_BIN=""
for d in \
    "${TOP}/prebuilts/clang/host/linux-x86/clang-r547379/bin" \
    "${TOP}"/prebuilts/clang/host/linux-x86/clang-r*/bin; do
    if [ -x "${d}/clang" ]; then
        CLANG_BIN="${d}"
        break
    fi
done
[ -n "${CLANG_BIN}" ] || { echo "ERROR: prebuilt clang not found" >&2; exit 1; }

BUILD_TOOLS_BIN="${TOP}/prebuilts/build-tools/linux-x86/bin"
TOOLS_PATH="${CLANG_BIN}:${BUILD_TOOLS_BIN}"
if [ -d "${TOP}/prebuilts/gcc/linux-x86/aarch64/aarch64-linux-gnu/bin" ]; then
    TOOLS_PATH="${TOOLS_PATH}:${TOP}/prebuilts/gcc/linux-x86/aarch64/aarch64-linux-gnu/bin"
fi
export PATH="${TOOLS_PATH}:/usr/local/bin:/usr/bin:/bin"

HOST_CC="${CLANG_BIN}/clang"
HOST_CXX="${CLANG_BIN}/clang++"
KMAKE="make"
if [ -x "${BUILD_TOOLS_BIN}/make" ]; then
    KMAKE="${BUILD_TOOLS_BIN}/make"
fi
JOBS="$(nproc 2>/dev/null || echo 16)"

KOBJ="${WORK_DIR}/kobj"
MWORK="${WORK_DIR}/mwork"
mkdir -p "${KOBJ}" "${MWORK}" "${OUT_DIR}"

if [ -n "${PREBUILT_GKI_OUT}" ] && [ -f "${TOP}/${PREBUILT_GKI_OUT}/Module.symvers" ] && [ -d "${TOP}/${PREBUILT_GKI_OUT}/include/generated" ]; then
    KOBJ="${TOP}/${PREBUILT_GKI_OUT}"
elif [ ! -f "${KOBJ}/Module.symvers" ]; then
    ${KMAKE} -j"${JOBS}" -C "${TOP}/${KERNEL_SRC}" O="${KOBJ}" \
        ARCH=arm64 SUBARCH=arm64 LLVM=1 LLVM_IAS=1 \
        CC=clang LD=ld.lld AR=llvm-ar NM=llvm-nm STRIP=llvm-strip \
        OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump READELF=llvm-readelf \
        HOSTCC="${HOST_CC}" HOSTCXX="${HOST_CXX}" PAHOLE=true PERL=/usr/bin/perl \
        CROSS_COMPILE=aarch64-linux-gnu- "${KERNEL_CFG}"
    ${KMAKE} -j"${JOBS}" -C "${TOP}/${KERNEL_SRC}" O="${KOBJ}" \
        ARCH=arm64 SUBARCH=arm64 LLVM=1 LLVM_IAS=1 \
        CC=clang LD=ld.lld AR=llvm-ar NM=llvm-nm STRIP=llvm-strip \
        OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump READELF=llvm-readelf \
        HOSTCC="${HOST_CC}" HOSTCXX="${HOST_CXX}" PAHOLE=true PERL=/usr/bin/perl \
        CROSS_COMPILE=aarch64-linux-gnu-
fi

rm -rf "${MWORK}"
mkdir -p "${MWORK}"
cp -a "${TOP}/${EXT_ROOT}/." "${MWORK}/"

SYMVERS="${MWORK}/kj7_vendor_extra.symvers"
python3 "${MWORK}/scripts/gen_vendor_symvers.py" \
    --nm "${CLANG_BIN}/llvm-nm" \
    --prefix-dir "${TOP}/${VENDOR_MOD_DIR}" \
    --out "${SYMVERS}"

${KMAKE} -j"${JOBS}" -C "${TOP}/${KERNEL_SRC}" O="${KOBJ}" \
    ARCH=arm64 SUBARCH=arm64 LLVM=1 LLVM_IAS=1 \
    CC=clang LD=ld.lld AR=llvm-ar NM=llvm-nm STRIP=llvm-strip \
    OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump READELF=llvm-readelf \
    HOSTCC="${HOST_CC}" HOSTCXX="${HOST_CXX}" PAHOLE=true PERL=/usr/bin/perl \
    CROSS_COMPILE=aarch64-linux-gnu- \
    M="${MWORK}" \
    KBUILD_EXTRA_SYMBOLS="${SYMVERS}" \
    modules

for rel in \
    display/mtk_drm_panels/nt37703a_fhdp_dsi_vdo_dsc_tm_tm_120hz_kj7.ko \
    display/mtk_drm_panels/rm69220_fhdp_dsi_vdo_dsc_csot_csot_120hz_kj7.ko \
    nfc/st21nfc/st21nfc.ko \
    touchscreen/gt9916_common/gt9916_common.ko; do
    "${CLANG_BIN}/llvm-strip" --strip-debug "${MWORK}/${rel}" -o "${OUT_DIR}/$(basename "${rel}")"
done
