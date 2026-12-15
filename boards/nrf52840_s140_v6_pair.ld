/* Linker script to configure memory regions. */
/* Based on the Adafruit nRF52 BSP nrf52840_s140_v6.ld, with the top two
 * application pages reserved for the pairing journal (base 0xEB000). */

SEARCH_DIR(.)
GROUP(-lgcc -lc -lnosys)

MEMORY
{
  FLASH (rx)     : ORIGIN = 0x26000, LENGTH = 0xEB000 - 0x26000

  /* SRAM required by Softdevice depends on the Attribute Table size,
   * Vendor UUID count, Max ATT MTU and concurrent links. */
  RAM (rwx) :  ORIGIN = 0x20006000, LENGTH = 0x20040000 - 0x20006000
}

SECTIONS
{
  . = ALIGN(4);
  .svc_data :
  {
    PROVIDE(__start_svc_data = .);
    KEEP(*(.svc_data))
    PROVIDE(__stop_svc_data = .);
  } > RAM

  .fs_data :
  {
    PROVIDE(__start_fs_data = .);
    KEEP(*(.fs_data))
    PROVIDE(__stop_fs_data = .);
  } > RAM
} INSERT AFTER .data;

INCLUDE "nrf52_common.ld"
