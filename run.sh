#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
mode=${1-flash}
case "$mode" in
    build|flash|full) ;;
    *) echo 'Usage: ./run.sh [build|flash|full]' >&2; exit 2 ;;
esac

# Read the target chip from the single source of truth: src/config_unify.h.
chip_id=$(sed -nE 's/^[[:space:]]*#define[[:space:]]+UNIFY_CHIP[[:space:]]+([0-9]+).*/\1/p' src/config_unify.h | head -n1)
case "$chip_id" in
    52840) chip=nrf52840 ;;
    52833) chip=nrf52833 ;;
    *) echo 'config_unify.h: UNIFY_CHIP must be 52840 or 52833' >&2; exit 2 ;;
esac
echo "Target chip: $chip (from src/config_unify.h)"
shopt -s globstar nullglob
pkg=${PACKAGES_DIR:-$(cygpath -u "$USERPROFILE")/.platformio/packages}
export PATH="$pkg/toolchain-gccarmnoneeabi/bin:$PATH"
fw=${BSP_DIR:-$pkg/framework-arduinoadafruitnrf52}
cmsis=${CMSIS_DIR:-$pkg/framework-cmsis/CMSIS}
sdk=${NRF5_SDK:-/d/project/nRF5_SDK_17.1.0_ddde560}
core=$fw/cores/nRF5
usb=$fw/libraries/Adafruit_TinyUSB_Arduino/src

# Chip-specific settings.
if [[ $chip == nrf52840 ]]; then
    jlink_device=nRF52840_xxAA
    variant=$fw/variants/feather_nrf52840_express
    esb_config=$sdk/examples/proprietary_rf/esb_ptx/pca10056/blank/config
    linker=$PWD/boards/nrf52840_s140_v6_pair.ld
    bootloader=$fw/bootloader/feather_nrf52840_express/feather_nrf52840_express_bootloader-0.9.1_s140_6.1.1.hex
    sd_source=$bootloader
    mbr_end=0x26000
    sd_api=s140_nrf52_6.1.1_API
    chip_flags=(-DARDUINO_NRF52840_FEATHER -DNRF52840_XXAA)
    usb_flags=(-DUSBCON -DUSE_TINYUSB -DUSB_VID=0x239A -DUSB_PID=0x8029
        '-DUSB_PRODUCT="Feather nRF52840 Express"' '-DUSB_MANUFACTURER="Adafruit"')
    usb_dirs=("$usb" "$usb/arduino")
    compile_tinyusb=1
else
    jlink_device=nRF52833_xxAA
    variant=$fw/variants/feather_nrf52833_express
    esb_config=$sdk/examples/proprietary_rf/esb_ptx/pca10100/blank/config
    linker=$PWD/boards/nrf52833_s140_v7_pair.ld
    # Use the S140 7.2.0 SoftDevice shipped with the nRF5 SDK directly.
    # The Feather 52833 bootloader bundles S140 7.3.0, which is not what we want.
    bootloader=$fw/bootloader/feather_nrf52833_express/feather_nrf52833_express_bootloader-0.9.1_s140_7.3.0.hex
    softdevice=$sdk/components/softdevice/s140/hex/s140_nrf52_7.2.0_softdevice.hex
    sd_source=$softdevice
    mbr_end=0x27000
    sd_api=s140_nrf52_7.3.0_API
    # No USB CDC: route the BSP core's printf()/_write to Segger RTT.
    chip_flags=(-DARDUINO_NRF52833_FEATHER -DNRF52833_XXAA
        -DCFG_LOGGER=2 -DCFG_SYSVIEW=0 -include "$PWD/boards/stub/serial_bridge.h")
    # Feather 52833 uses RTT only; no USB CDC. The BSP's SPI.cpp still
    # #include <Adafruit_TinyUSB.h> on nRF52833, so put a stub header first
    # on the include path and do not compile the TinyUSB sources at all.
    usb_flags=()
    usb_dirs=("$PWD/boards/stub")
    compile_tinyusb=0
fi
sd=$core/nordic/softdevice/$sd_api/include
out=build/$chip
mkdir -p "$out"
cpu=(-mthumb -mcpu=cortex-m4 -mfloat-abi=hard -mfpu=fpv4-sp-d16)
flags=("${cpu[@]}" -Ofast -ffunction-sections -fdata-sections -Wall -nostdlib
    --param max-inline-insns-single=500 "${chip_flags[@]}"
    -DF_CPU=64000000L -DARDUINO=10804 -DARDUINO_ARCH_NRF52 -DARDUINO_NRF52_ADAFRUIT
    '-DARDUINO_BSP_VERSION="1.7.0"' -DNRF52_SERIES -DLFS_NAME_MAX=64 -DDX_CC_TEE
    -DS140 -DSOFTDEVICE_PRESENT -DCFG_DEBUG=0 -DUNIFYING_HARDWARE_AES=0
    "${usb_flags[@]}")
for dir in "$fw/libraries/SPI" include src src/esb src/pair src/flash src/unifying src/aes \
    "$sdk/components/proprietary_rf/esb" "$sdk/components/libraries"/{util,delay} \
    "$esb_config" \
    "${usb_dirs[@]}" "$variant" "$core" \
    "$cmsis"/{Core,DSP}/Include "$core/nordic" "$core/nordic/nrfx" \
    "$core/nordic/nrfx"/{hal,mdk,soc,drivers/include,drivers/src} "$sd" "$sd/nrf52" \
    "$core/freertos"/{Source/include,config,portable/GCC/nrf52,portable/CMSIS/nrf52} \
    "$core/sysview"/{SEGGER,Config}; do
    flags+=(-I"$dir")
done
objects=()
compile() {
    local src obj
    for src in "$@"; do
        obj="$out/$group-${#objects[@]}-${src##*/}.o"
        case $src in
            *.cpp) compiler=(arm-none-eabi-g++ -std=gnu++11 -fno-rtti -fno-exceptions -fno-threadsafe-statics) ;;
            *.c) compiler=(arm-none-eabi-gcc -std=gnu11) ;;
            *.S) compiler=(arm-none-eabi-gcc -x assembler-with-cpp) ;;
        esac
        "${compiler[@]}" "${flags[@]}" -c "$src" -o "$obj"
        objects+=("$obj")
    done
}
echo "Building application and USB for $chip..."
group=app
compile src/**/*.{c,cpp,S}
if [[ $compile_tinyusb -eq 1 ]]; then
    compile "$usb"/**/*.{c,cpp}
fi
app=("${objects[@]}")
objects=()
echo 'Building Arduino core and variant...'
group=core
compile "$fw/libraries/SPI"/*.cpp "$variant"/*.cpp "$core"/**/*.{c,cpp,S}
rm -f "$out/core.a"
arm-none-eabi-ar rcs "$out/core.a" "${objects[@]}"
elf=$out/firmware.elf
# Project linker scripts keep two application pages free for the pairing journal.
arm-none-eabi-g++ "${cpu[@]}" -Ofast -u _printf_float --specs=nano.specs --specs=nosys.specs \
    -Wl,--gc-sections,--relax -Wl,--wrap={malloc,free,realloc,calloc} \
    -L"$core/linker" -T"$linker" -L"$cmsis/DSP/Lib/GCC" \
    "${app[@]}" -Wl,--start-group "$out/core.a" -lm -larm_cortexM4lf_math -Wl,--end-group -o "$elf"
arm-none-eabi-objcopy -O ihex "$elf" "$out/firmware.hex"
arm-none-eabi-size "$elf"
cygpath -aw "$out/firmware.hex"

image="$out/firmware.hex"
if [[ $mode == full ]]; then
    # Keep the MBR and SoftDevice only. Exclude the Feather bootloader and UICR.
    # sd_source is the bundled bootloader on 52840 and the standalone S140 7.2.0
    # hex from the SDK on 52833.
    srec="$pkg/tool-sreccat/srec_cat.exe"
    stack="$out/softdevice.hex"
    "$srec" "$sd_source" -Intel -crop 0 "$mbr_end" -o "$stack" -Intel
    "$srec" "$stack" -Intel "$out/firmware.hex" -Intel -o "$out/combined.hex" -Intel
    cygpath -aw "$stack" "$out/combined.hex"
    image="$out/combined.hex"
fi
cat > "$out/flash.jlink" <<EOF
r
h
loadfile $image
r
g
exit
EOF
[[ $mode == build ]] && exit 0
jlink=${JLINK_EXE:-'/c/Program Files (x86)/SEGGER/JLink/JLink.exe'}
if [[ ! -x $jlink ]]; then
    jlink=$(command -v JLink.exe) || { echo 'Set JLINK_EXE to JLink.exe' >&2; exit 1; }
fi
"$jlink" -Device "$jlink_device" -If SWD -Speed 1000 -AutoConnect 1 -ExitOnError 1 -NoGui 1 -CommanderScript "$out/flash.jlink"
