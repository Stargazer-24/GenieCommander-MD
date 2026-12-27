#include "asm_mac.i"

.equ ADDR_CONTROL_REG,      0x000000
.equ ADDR_STATUS_REG,       0x000002
.equ ADDR_FIRST_CODE_REG,   0x000004

.equ ADDR_HEADER_CHECKSUM,  0x00018E
.equ ADDR_HEADER_ROM_END,   0x0000A4

.equ ADDR_IO_CONTROL_PORT1, 0xA10009
.equ ADDR_IO_CONTROL_PORT2, 0xA1000B
.equ ADDR_IO_CONTROL_PORT3, 0xA1000D

.equ ADDR_ROM_EP_PTR,       0x000004
.equ ADDR_ROM_INIT_SP,      0x000000

*-----------------------------------------------------------------------------

func read_rom_header_proc
    movem.l     %d1/%d7/%a0-%a1, -(%sp)             // Save CPU registers
    move.b      #6, (ADDR_CONTROL_REG)              // Enable cart registers + map cartridge
    movea.l     20(%sp), %a0                        // Load target pointer (it must be word-aligned!)
    lea         (rom_header), %a1                   // Load source pointer (fixed at 0x100)
    move.l      #(0x40-1), %d7                      // Size of header is 0x100 bytes -> 0x40 dwords (-1 is for dbf instruction)

rrh_copy_loop:
    move.l      (%a1)+, %d1
    move.l      %d1, (%a0)+
    dbf         %d7, rrh_copy_loop

    move.b      #0, (ADDR_CONTROL_REG)              // Disable cart registers + unmap cartridge
    movem.l     (%sp)+, %d1/%d7/%a0-%a1             // Restore CPU registers
    rts
.globl read_rom_header_end
read_rom_header_end: dc.w   0                       // Function end marker

*-----------------------------------------------------------------------------

func download_codes_proc
    movem.l     %d1/%d2/%d7/%a0-%a1, -(%sp)         // Save CPU registers
    move.b      #2, (ADDR_CONTROL_REG)              // Enable control registers
    move.l      28(%sp), d7                         // Load number of codes in d7
    movea.l     24(%sp), %a0                        // Load target pointer in a0
    lea         (ADDR_FIRST_CODE_REG), %a1          // Load source pointer in a1
    move.w      (ADDR_CONTROL_REG), %d0             // Read control register
    move.b      %d0, %d2                            // Save control register (validity flags) in d2
    subq.w      #1, d7                              // Adjust loop counter for dbf instruction

dc_codes_loop:
    lsr.b       #1, %d0                             // Check if 'valid' bit is set for code
    bcs.s       dc_download_code

    addq.l      #6, %a0                             // Increment target pointer by code size
    addq.l      #6, %a1                             // Increment source pointer by code size
    bra.s       dc_codes_loop_continue

dc_download_code:
    move.l      (%a1)+, %d1                         // Copy code 32bit address + 16bit value
    move.l      %d1, (%a0)+
    move.w      (%a1)+, %d1
    move.w      %d1, (%a0)+

dc_codes_loop_continue:
    dbf         %d7, dc_codes_loop                  // Do it for each code

    move.b      %d2, %d0                            // Set return value in d0 (validity flags)
    move.b      #0, (ADDR_CONTROL_REG)              // Disable control registers
    movem.l     (%sp)+, %d1/%d2/%d7/%a0-%a1         // Restore CPU registers
    rts                                             // Returned value is in d0

.globl download_codes_end
download_codes_end: dc.w   0                        // Function end marker

*-----------------------------------------------------------------------------

func calculate_checksum_proc
    movem.l     %d7/%a0, -(%sp)                     // Save CPU registers
    move.b      #6, (ADDR_CONTROL_REG)              // Enable cart registers + map cartridge
    move.l      16(%sp), %d7                        // Load end pointer into %a1
    movea.l     #0x200, %a0                         // Load EP address in a0
    move.l      #0, d0                              // Checksum - return value in d0

cc_loop:
    add.w       (%a0)+, %d0
    cmpa.l      %d7, %a0
    bls.s       cc_loop

    move.b      #0, (ADDR_CONTROL_REG)              // Disable control registers
    movem.l     (%sp)+, %d7/%a0                     // Restore CPU registers
    rts

.globl calculate_checksum_end
calculate_checksum_end: dc.w 0                      // Function end marker

*-----------------------------------------------------------------------------

func is_cold_start_proc
    move.b      #2, (ADDR_CONTROL_REG)              // Enable control registers
    move.w      (ADDR_STATUS_REG), %d0              // Read STATUS cart register
    move.b      #0, (ADDR_CONTROL_REG)              // Disable control registers
    andi.w      #1, %d0                             // Isolate initialization bit
    eor.w       #1, %d0                             // Invert initialization bit
    rts

.globl is_cold_start_end
is_cold_start_end: dc.w 0                           // Function end marker

*-----------------------------------------------------------------------------

func upload_codes_and_launch_proc                   // Function does not return - don't care about saving CPU registers
    movea.l     4(%sp), %a1                         // Load source codes pointer argument in a1
    move.l      8(%sp), %d0                         // Load flags argument in d0
    move.l      12(%sp), %d7                        // Load number of codes argument in d7
    move.w      #0x600, (ADDR_CONTROL_REG)          // Enable cart registers + map cartridge + disable all codes
    lea         (ADDR_FIRST_CODE_REG), %a0          // Pointer to hardware registers file in a0
    moveq       #1, %d2                             // Current bit position in d2
    moveq       #0, %d3                             // New CONTROL register value in d3
    moveq       #0, %d4                             // Checksum delta in d4
    subq.w      #1, %d7                             // Adjust loop counter for dbf instruction

ucal_codes_loop:
    lsr.b       #1, %d0                             // Check if current code is valid
    bcs.s       ucal_upload_code

    addq.l      #6, %a0                             // Increment target pointer by code size (32bit+16bit)
    addq.l      #6, %a1                             // Increment source pointer by code size (32bit+16bit)
    bra.s       ucal_codes_loop_continue

ucal_upload_code:
    move.l      (%a1)+, %d1
    move.l      %d1, (%a0)+                         // Upload 32bit address
    movea.l     %d1, %a2                            // Save code address in a2
    move.w      (%a1)+, %d1
    move.w      %d1, (%a0)+                         // Upload 16bit value
    or.w        %d2, %d3                            // Mark code as valid
    cmpa        (ADDR_HEADER_ROM_END), %a2          // Don't update checksum if code address is < EP or > ROM_END
    bhi.s       ucal_codes_loop_continue

    cmpa        (ADDR_ROM_EP_PTR), %a2
    blo.s       ucal_codes_loop_continue

    sub.w       (%a2), %d4                          // Decrement checksum delta by original value at code address
    add.w       %d1, %d4                            // Increment checksum delta by new value at code address

ucal_codes_loop_continue:
    lsl.b       #1, %d2
    dbf         %d7, ucal_codes_loop                // Loop for number of codes

    lsr.b       #1, %d0                             // Check if 'fix checksum' bit is set
    bcc.s       ucal_launch_game

    add.w       (ADDR_HEADER_CHECKSUM), %d4         // Sum checksum from header with calculated checksum delta
    move.w      %d4, (%a0)                          // Upload new checksum value
    or.w        %d2, %d3                            // Mark checksum code is valid in status register

ucal_launch_game:
    move.w      #1, (ADDR_STATUS_REG)               // Set initialization flag
    ori.w       #0x700, %d3                         // Set 'armed' bit
    move.w      %d3, (ADDR_CONTROL_REG)             // Write to control register
    move.b      #0, (ADDR_IO_CONTROL_PORT1)         // Fake cold start: reset I/O control registers
    move.b      #0, (ADDR_IO_CONTROL_PORT2)
    move.b      #0, (ADDR_IO_CONTROL_PORT3)
    movea.l     (ADDR_ROM_INIT_SP), %sp             // Load initial stack pointer from ROM
    movea.l     (ADDR_ROM_EP_PTR), %a0              // Load OEP address from ROM
    jmp         (%a0)                               // Jump to ROM OEP

.globl upload_codes_and_launch_end
upload_codes_and_launch_end: dc.w   0               // Function end marker

*-----------------------------------------------------------------------------
