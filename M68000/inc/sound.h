# ifndef _SOUND_H_
# define _SOUND_H_

# include <types.h>

enum SoundId
{
    SID_SILENCE,
    SID_CURSOR_MOVE,
    SID_ERASE_CHAR,
    SID_ADD_CHAR,
    SID_ERROR,
    SID_CLEAR,
};

void load_null_sound_driver();
void load_sound_driver(const u8 *p_driver, u16 size);
void play_sound(enum SoundId id);
void stop_sound();
void reset_psg();

# endif /* _SOUND_H_ */
