/* pc_hooks.h - calls between the game (rewritten by build.sh) and the PC side */
#ifndef PC_HOOKS_H
#define PC_HOOKS_H

#include <stdint.h>

/* Board side: called by the rewritten game code */
void     pc_gfx_write(uint32_t word);   /* was: GFX_CMD = word                */
uint32_t pc_io_in(void);                /* was: IO_IN (switches and buttons)  */
void     pc_io_out(uint32_t value);     /* was: IO_OUT (LEDs and HEX)         */
uint32_t pc_ps2_data(void);             /* was: PS2_DATA. Bit 8 = valid, bits 7..0 = byte. Reading pops one byte. */
uint32_t pc_ps2_status(void);           /* was: PS2_STATUS. Bit 0 = data waiting, bit 1 = overflow. */

/* PC side: called by pc_platform.c */
void pc_ps2_init(void);
void pc_ps2_key(int glfw_key, int action);   /* GLFW key code and action */

#endif