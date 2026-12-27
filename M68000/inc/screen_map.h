# ifndef _SCREEN_MAP_H_
# define _SCREEN_MAP_H_

# include <types.h>

enum FieldType
{
    FIELD_UNDEFINED = 0,
    FIELD_CODES,
    FIELD_KEYBOARD,
    FIELD_SETTINGS
};

enum SettingsType
{
    SETTINGS_CHECKSUM,
};

# define SCREEN_MAP_WIDTH   40
# define SCREEN_MAP_HEIGHT  20 /* 28 */

struct CursorPos;

struct CodePos
{
    u8 row;
    u8 col;
};

u8 screen_map_value(const struct CursorPos *p_screen_pos);
enum FieldType field_type(u8 value);
u8 alphabet_char_index(u8 value);
enum SettingsType settings_type(u8 value);
struct CodePos text_codes_position(u8 value);
u8 vertical_move_is_allowed(u8 value);
char move_delta(u8 value);

# define INIT_INPUT_CURSOR_X 23
# define INIT_INPUT_CURSOR_Y 6

# define INIT_EDIT_CURSOR_X 8
# define INIT_EDIT_CURSOR_Y 4

# endif /* _SCREEN_MAP_H_ */
