# include "sound.h"

/* delay for accessing Z80 */
# define DELAY_Z80() asm volatile("movem %d0, -(%sp) \n\t move.w #20, %d0 \n\t dbf %d0, . \n\t movem (%sp)+, %d0")

# define ADDR_Z80_BUS_REQ       0xA11100
# define ADDR_Z80_RESET         0xA11200
# define ADDR_Z80_RAM_START     0xA00000
# define ADDR_CMD_PORT          (ADDR_Z80_RAM_START+0x50)
# define ADDR_PSG_REG           0xC00011

static const u8 null_audio_driver[] = {
    0xF3,       /* DI */
    0xED, 0x56, /* IM 1 (interrupt mode = 1) */
    0x18, 0xFE  /* JR $ (infinite loop) */
};

void load_sound_driver(const u8 *p_driver, u16 size)
{
    vu16 * pw_reset = (vu16 *)ADDR_Z80_RESET;
    vu16 * pw_bus_req = (vu16 *)ADDR_Z80_BUS_REQ;

    /* Z80 RAM can't be accessed while Z80 is held reset */
    *pw_reset = 0;          /* assert Z80 reset */
    *pw_bus_req = 0x100;    /* request bus (pause Z80) */
    *pw_reset = 0x100;      /* release reset */

    /* must use byte access for Z80 RAM */
    vu8* p_z80_ram = (vu8 *)ADDR_Z80_RAM_START;
    for (u16 i = 0; i < size; i++)
        p_z80_ram[i] = p_driver[i];

    *pw_reset = 0;      /* assert Z80 reset */
    DELAY_Z80();        /* wait at least 192 cycles, otherwise YM2612 may not work correctly */
    *pw_reset = 0x100;  /* release Z80 reset */
    *pw_bus_req = 0;    /* release Z80 bus (unpause Z80) */
}

void load_null_sound_driver()
{
    load_sound_driver(null_audio_driver, sizeof(null_audio_driver));
}

void play_sound(enum SoundId id)
{
    vu16 * pw_bus_req = (vu16 *)ADDR_Z80_BUS_REQ;

    *pw_bus_req = 0x100; /* request Z80 bus (pause Z80) */

    while ( (*(vu8*)pw_bus_req) & 1 )
        ; /* wait until lock is acquired */

    *(vu8 *)ADDR_CMD_PORT = (u8)id | 0x80;

    *pw_bus_req = 0; /* release Z80 bus (resume Z80) */
}

void stop_sound()
{
    play_sound(SID_SILENCE);
}

void reset_psg()
{
    vu8 *ppsg = (vu8 *)ADDR_PSG_REG;

    /* silence SN76489 PSG channels */
    *ppsg = 0x9F;
    *ppsg = 0xBF;
    *ppsg = 0xDF;
    *ppsg = 0xFF;
}
