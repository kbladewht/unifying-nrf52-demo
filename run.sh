#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
mode=${1-flash}
case "$mode" in
    build|flash|full) ;;
    *) echo 'Usage: ./run.sh [build|flash|full]' >&2; exit 2 ;;
esac
shopt -s globstar nullglob
pkg=${PACKAGES_DIR:-$(cygpath -u "$USERPROFILE")/.platformio/packages}
export PATH="$pkg/toolchain-gccarmnoneeabi/bin:$PATH"
fw=${BSP_DIR:-$pkg/framework-arduinoadafruitnrf52}
cmsis=${CMSIS_DIR:-$pkg/framework-cmsis/CMSIS}
sdk=${NRF5_SDK:-/d/project/nRF5_SDK_17.1.0_ddde560}
core=$fw/cores/nRF5
variant=$fw/variants/feather_nrf52840_express
usb=$fw/libraries/Adafruit_TinyUSB_Arduino/src

sd=$core/nordic/softdevice/s140_nrf52_6.1.1_API/include
out=build
mkdir -p "$out"
cpu=(-mthumb -mcpu=cortex-m4 -mfloat-abi=hard -mfpu=fpv4-sp-d16)
flags=("${cpu[@]}" -Ofast -ffunction-sections -fdata-sections -Wall -nostdlib
    --param max-inline-insns-single=500 -DARDUINO_NRF52840_FEATHER -DNRF52840_XXAA
    -DF_CPU=64000000L -DARDUINO=10804 -DARDUINO_ARCH_NRF52 -DARDUINO_NRF52_ADAFRUIT
    '-DARDUINO_BSP_VERSION="1.7.0"' -DNRF52_SERIES -DLFS_NAME_MAX=64 -DDX_CC_TEE
    -DS140 -DSOFTDEVICE_PRESENT -DCFG_DEBUG=0 -DUNIFYING_HARDWARE_AES=0
    -DUSBCON -DUSE_TINYUSB -DUSB_VID=0x239A -DUSB_PID=0x8029
    '-DUSB_PRODUCT="Feather nRF52840 Express"' '-DUSB_MANUFACTURER="Adafruit"')
for dir in "$fw/libraries/SPI" include src src/unifying src/aes "$sdk/components/proprietary_rf/esb" "$sdk/components/libraries"/{util,delay} "$sdk/examples/proprietary_rf/esb_ptx/pca10056/blank/config" "$usb" "$usb/arduino" "$variant" "$core"     "$cmsis"/{Core,DSP}/Include "$core/nordic" "$core/nordic/nrfx"     "$core/nordic/nrfx"/{hal,mdk,soc,drivers/include,drivers/src} "$sd" "$sd/nrf52"     "$core/freertos"/{Source/include,config,portable/GCC/nrf52,portable/CMSIS/nrf52}     "$core/sysview"/{SEGGER,Config}; do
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
echo 'Building application and USB...'
group=app
compile src/**/*.{c,cpp,S} "$usb"/**/*.{c,cpp}
app=("${objects[@]}")
objects=()
echo 'Building Arduino core and variant...'
group=core
compile "$fw/libraries/SPI"/*.cpp "$variant"/*.cpp "$core"/**/*.{c,cpp,S}
rm -f "$out/core.a"
arm-none-eabi-ar rcs "$out/core.a" "${objects[@]}"
elf=$out/firmware.elf
# Keep two pages below the BSP filesystem for the pairing journal.
sed 's/0xED000 - 0x26000/0xEB000 - 0x26000/' "$core/linker/nrf52840_s140_v6.ld" > "$out/pair.ld"
grep -q 'FLASH .*0xEB000 - 0x26000' "$out/pair.ld" || { echo 'Unexpected linker layout' >&2; exit 1; }
arm-none-eabi-g++ "${cpu[@]}" -Ofast -u _printf_float --specs=nano.specs --specs=nosys.specs     -Wl,--gc-sections,--relax -Wl,--wrap={malloc,free,realloc,calloc}     -L"$core/linker" -T"$out/pair.ld" -L"$cmsis/DSP/Lib/GCC"     "${app[@]}" -Wl,--start-group "$out/core.a" -lm -larm_cortexM4lf_math -Wl,--end-group -o "$elf"
arm-none-eabi-objcopy -O ihex "$elf" "$out/firmware.hex"
arm-none-eabi-size "$elf"
cygpath -aw "$out/firmware.hex"

image="$out/firmware.hex"
if [[ $mode == full ]]; then
    # Keep the MBR and S140 only. Exclude the Feather bootloader and UICR.
    bundle="$fw/bootloader/feather_nrf52840_express/feather_nrf52840_express_bootloader-0.9.1_s140_6.1.1.hex"
    srec="$pkg/tool-sreccat/srec_cat.exe"
    stack="$out/s140_nrf52_6.1.1.hex"
    "$srec" "$bundle" -Intel -crop 0 0x26000 -o "$stack" -Intel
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
"$jlink" -Device NRF52840_XXAA -If SWD -Speed 1000 -AutoConnect 1 -ExitOnError 1 -NoGui 1 -CommanderScript build/flash.jlink

