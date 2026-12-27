# include "input.h"

# define DELAY_JOY() asm volatile("nop \n\t nop"); /* delay for reading joypads */

void init_input()
{
    *(vu8 *)ADDR_JOY1_CONTROL_B = 0x40;
    *(vu8 *)ADDR_JOY2_CONTROL_B = 0x40;
    *(vu8 *)ADDR_JOY1_DATA_B = 0;
    *(vu8 *)ADDR_JOY1_DATA_B = 0;
}

/* Both joypads are read and combined. '1' - button up, '0' - button down. */
u8 read_joypads()
{
    u8 result = 0;
    u8 hi, lo;

    vu8 * pj1 = (vu8 *)ADDR_JOY1_DATA_B;
    *pj1 = 0x40;
    DELAY_JOY();
    lo = *pj1;
    *pj1 = 0;
    DELAY_JOY();
    hi = *pj1;
    result = (lo & 0x3F) | ((hi & 0x30) << 2);

    vu8 * pj2 = (vu8 *)ADDR_JOY2_DATA_B;
    *pj2 = 0x40;
    DELAY_JOY();
    lo = *pj2;
    *pj2 = 0;
    DELAY_JOY();
    hi = *pj2;
    result &= ((lo & 0x3F) | ((hi & 0x30) << 2));
    return result;
}
