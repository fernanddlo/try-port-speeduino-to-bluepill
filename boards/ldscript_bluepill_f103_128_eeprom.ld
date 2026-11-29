/*
 * ============================================================
 * Speeduino
 * STM32F103C8 - 128 KB Flash físico
 * ============================================================
 *
 * Divisão da Flash:
 *
 *   112 KB APPLICATION
 *    16 KB EEPROM EMULATION
 *   --------------------
 *   128 KB TOTAL
 *
 * Flash:
 *
 *   0x08000000 -------------------------
 *              |
 *              | 112 KB APPLICATION
 *              |
 *   0x0801C000 -------------------------
 *              |
 *              | 16 KB EEPROM EMULATION
 *              |
 *   0x08020000 -------------------------
 *
 * EEPROM:
 *   Base = 0x0801C000
 *   Size = 16 KB
 *
 * ============================================================
 */

ENTRY(Reset_Handler)


/*
 * Topo da RAM
 */
_estack = ORIGIN(RAM) + LENGTH(RAM);


/*
 * Valores mínimos utilizados pelo startup.
 */
_Min_Heap_Size = 0x200;
_Min_Stack_Size = 0x400;


/*
 * ============================================================
 * MEMORY
 * ============================================================
 */

MEMORY
{
    /*
     * STM32F103C8
     *
     * SRAM:
     * 20 KB
     */
    RAM (xrw) :
        ORIGIN = 0x20000000,
        LENGTH = 20K


    /*
     * Flash física:
     *
     * 128 KB total
     *
     * 16 KB finais reservados para EEPROM.
     *
     * 128 KB - 16 KB = 112 KB
     */
    FLASH (rx) :
        ORIGIN = 0x08000000,
        LENGTH = 112K
}


/*
 * ============================================================
 * SECTIONS
 * ============================================================
 */

SECTIONS
{
    /*
     * Interrupt vector table
     */
    .isr_vector :
    {
        . = ALIGN(4);

        KEEP(*(.isr_vector))

        . = ALIGN(4);

    } >FLASH


    /*
     * Código
     */
    .text :
    {
        . = ALIGN(4);

        *(.text)
        *(.text*)

        *(.glue_7)
        *(.glue_7t)

        *(.eh_frame)

        KEEP(*(.init))
        KEEP(*(.fini))

        . = ALIGN(4);

        _etext = .;

    } >FLASH


    /*
     * Dados somente leitura
     */
    .rodata :
    {
        . = ALIGN(4);

        *(.rodata)
        *(.rodata*)

        . = ALIGN(4);

    } >FLASH


    /*
     * ARM exception tables
     */
    .ARM.extab :
    {
        . = ALIGN(4);

        *(.ARM.extab* .gnu.linkonce.armextab.*)

        . = ALIGN(4);

    } >FLASH


    /*
     * ARM exception index
     */
    .ARM :
    {
        . = ALIGN(4);

        __exidx_start = .;

        *(.ARM.exidx*)

        __exidx_end = .;

        . = ALIGN(4);

    } >FLASH


    /*
     * Pre-initialization array
     */
    .preinit_array :
    {
        . = ALIGN(4);

        PROVIDE_HIDDEN(__preinit_array_start = .);

        KEEP(*(.preinit_array*))

        PROVIDE_HIDDEN(__preinit_array_end = .);

        . = ALIGN(4);

    } >FLASH


    /*
     * Initialization array
     */
    .init_array :
    {
        . = ALIGN(4);

        PROVIDE_HIDDEN(__init_array_start = .);

        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array*))

        PROVIDE_HIDDEN(__init_array_end = .);

        . = ALIGN(4);

    } >FLASH


    /*
     * Finalization array
     */
    .fini_array :
    {
        . = ALIGN(4);

        PROVIDE_HIDDEN(__fini_array_start = .);

        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array*))

        PROVIDE_HIDDEN(__fini_array_end = .);

        . = ALIGN(4);

    } >FLASH


    /*
     * Endereço dos dados inicializados na Flash
     */
    _sidata = LOADADDR(.data);


    /*
     * Dados inicializados
     */
    .data :
    {
        . = ALIGN(4);

        _sdata = .;

        *(.data)
        *(.data*)

        . = ALIGN(4);

        _edata = .;

    } >RAM AT> FLASH


    /*
     * Dados não inicializados
     */
    . = ALIGN(4);

    .bss :
    {
        . = ALIGN(4);

        _sbss = .;

        __bss_start__ = _sbss;

        *(.bss)
        *(.bss*)

        *(COMMON)

        . = ALIGN(4);

        _ebss = .;

        __bss_end__ = _ebss;

    } >RAM


    /*
     * Heap + Stack
     */
    ._user_heap_stack :
    {
        . = ALIGN(8);

        PROVIDE(end = .);
        PROVIDE(_end = .);

        . = . + _Min_Heap_Size;

        . = . + _Min_Stack_Size;

        . = ALIGN(8);

    } >RAM


    /*
     * ========================================================
     * Informações que não devem ocupar Flash executável.
     * ========================================================
     */

    /DISCARD/ :
    {
        *(.ARM.attributes)
        *(.comment)
    }


    /*
     * ARM attributes
     */
    .ARM.attributes 0 :
    {
        KEEP(*(.ARM.attributes))
    }
}


/*
 * ============================================================
 * Símbolos da EEPROM
 * ============================================================
 *
 * 16 KB:
 *
 * 0x0801C000
 *      até
 * 0x08020000
 *
 * ============================================================
 */

PROVIDE(__eeprom_start = 0x0801C000);
PROVIDE(__eeprom_end   = 0x08020000);
PROVIDE(__eeprom_size  = 0x4000);