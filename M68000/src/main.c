# include <types.h>
# include <memory.h>
# include <asm.h>
# include <sys.h>

# include "asm/psg_sound.h"
# include "codes.h"
# include "exec_from_ram.h"
# include "input.h"
# include "display.h"
# include "sound.h"
# include "common.h"
# include "string.h"
# include "screen_map.h"
# include "mem.h"

# include "codes_db.h"
# include "codes_db_toc.h"

# define ADDR_VERSION_REG_B         0xA10001
# define ADDR_EXP_PORT_CONTROL_B    0xA1000D
# define ADDR_TMSS_REG              0xA14000

# define ROM_SIGNATURE 0x53454741 /* 'SEGA' */

# define SCREEN_SAVER_TIMEOUT (5*60*60) /* 5 min on NTSC, 6 min on PAL systems */

/* layout constants */
# define ABOUT_WND_LEFT     5
# define ABOUT_WND_TOP      4
# define ABOUT_WND_WIDTH    30
# define ABOUT_WND_HEIGHT   16
# define ABOUT_WND_ROW(num) (ABOUT_WND_TOP + (num)*FONT_HEIGHT)
# define ABOUT_WND_COL(num) (ABOUT_WND_LEFT + (num)*FONT_WIDTH)

# define KEYBOARD_LEFT          22
# define KEYBOARD_TOP           4
# define KEYBOARD_WIDTH         12
# define KEYBOARD_HEIGHT        6
# define KEYBOARD_RIGHT         (KEYBOARD_LEFT + KEYBOARD_WIDTH - FONT_WIDTH)
# define KEYBOARD_BOTTOM        (KEYBOARD_TOP + KEYBOARD_HEIGHT - FONT_HEIGHT)

# define KEYBOARD_FRAME_LEFT    (KEYBOARD_LEFT-2*FONT_WIDTH)
# define KEYBOARD_FRAME_TOP     (KEYBOARD_TOP-FONT_HEIGHT)
# define KEYBOARD_FRAME_WIDTH   (KEYBOARD_WIDTH+4*FONT_WIDTH)
# define KEYBOARD_FRAME_HEIGHT  (KEYBOARD_HEIGHT+2*FONT_HEIGHT)

# define EDITOR_LEFT         8
# define EDITOR_TOP          4
# define EDITOR_SEP_X        (EDITOR_LEFT + 4)
# define EDITOR_ROW_Y(nrow)  (EDITOR_TOP + ((nrow)-1)*FONT_HEIGHT)
# define EDITOR_WIDTH        9
# define EDITOR_HEIGHT       (NUM_CODES*2)
# define EDITOR_RIGHT        (EDITOR_LEFT + EDITOR_WIDTH - FONT_WIDTH)
# define EDITOR_BOTTOM       (EDITOR_TOP + EDITOR_HEIGHT - FONT_HEIGHT)

# define EDITOR_FRAME_LEFT   (EDITOR_LEFT-4*FONT_WIDTH)
# define EDITOR_FRAME_TOP    (EDITOR_TOP-FONT_HEIGHT)
# define EDITOR_FRAME_WIDTH  (EDITOR_WIDTH+6*FONT_WIDTH)
# define EDITOR_FRAME_HEIGHT (EDITOR_HEIGHT+2*FONT_HEIGHT)

# define MENU_WND_LEFT      12
# define MENU_WND_TOP       6
# define MENU_WND_WIDTH     15
# define MENU_WND_HEIGHT    12
# define MENU_WND_ROW(num)  (MENU_WND_TOP + (num)*FONT_HEIGHT)
# define MENU_WND_COL(num)  (MENU_WND_LEFT + (num)*FONT_WIDTH)
# define MENU_WND_ITEMS_NUM 4
# define MENU_WIDTH         (MENU_WND_WIDTH - 2*FONT_WIDTH)

# define INFO_WND_LEFT      2
# define INFO_WND_TOP       2
# define INFO_WND_WIDTH     35
# define INFO_WND_HEIGHT    18
# define INFO_WND_ROW(num)  (INFO_WND_TOP + (num)*FONT_HEIGHT)
# define INFO_WND_COL(num)  (INFO_WND_LEFT + (num)*FONT_WIDTH)

# define GAMES_WND_LEFT                 2
# define GAMES_WND_TOP                  2
# define GAMES_WND_WIDTH                36
# define GAMES_WND_HEIGHT               22
# define GAMES_WND_RIGHT                (GAMES_WND_LEFT + GAMES_WND_WIDTH - FONT_WIDTH)
# define GAMES_WND_ROW(num)             (GAMES_WND_TOP + (num)*FONT_HEIGHT)
# define GAMES_WND_COL(num)             (GAMES_WND_LEFT + (num)*FONT_WIDTH)
# define GAMES_WND_COL_SBAR             GAMES_WND_COL(GAMES_WND_WIDTH-2*FONT_WIDTH)
# define GAMES_WND_LIST_ROW(num)        GAMES_WND_ROW((num)+2)
# define GAMES_WND_LIST_ROWS            7
# define GAMES_WND_LIST_WIDTH           (GAMES_WND_WIDTH - 2*FONT_WIDTH)
# define GAMES_WND_SCROLL_RANGE         (GAMES_WND_LIST_ROWS-2)
# define GAMES_WND_SCROLL_FIRST_ROW     2
# define GAMES_WND_SCROLL_LAST_ROW      6

# define CHKSUM_WND_LEFT                7
# define CHKSUM_WND_TOP                 8
# define CHKSUM_WND_WIDTH               25
# define CHKSUM_WND_HEIGHT              6
# define CHKSUM_WND_ROW(num)            (CHKSUM_WND_TOP + (num)*FONT_HEIGHT)
# define CHKSUM_WND_COL(num)            (CHKSUM_WND_LEFT + (num)*FONT_WIDTH)

# define CHEATS_WND_LEFT                0
# define CHEATS_WND_TOP                 0
# define CHEATS_WND_WIDTH               SCREEN_WIDTH_TILES
# define CHEATS_WND_HEIGHT              SCREEN_HEIGHT_TILES
# define CHEATS_WND_RIGHT               (CHEATS_WND_LEFT + CHEATS_WND_WIDTH - FONT_WIDTH)
# define CHEATS_WND_ROW(num)            (CHEATS_WND_TOP + (num)*FONT_HEIGHT)
# define CHEATS_WND_COL(num)            (CHEATS_WND_LEFT + (num)*FONT_WIDTH)
# define CHEATS_WND_COL_DESCR           CHEATS_WND_COL(7)
# define CHEATS_WND_DESCR_COL_WIDTH     (CHEATS_WND_RIGHT-CHEATS_WND_COL_DESCR)
# define CHEATS_WND_LIST_ROW(num)       CHEATS_WND_ROW((num)+2)
# define CHEATS_WND_EXT_DESCR_ROW(num)  CHEATS_WND_ROW((num)+7)
# define CHEATS_WND_CODES_ROW(num)      CHEATS_WND_ROW((num)+10)
# define CHEATS_WND_LIST_ROWS           4

# define ERROR_WND_TOP      8
# define ERROR_WND_HEIGHT   6
# define ERROR_WND_ROW(num) ((ERROR_WND_TOP) + (num)*(FONT_HEIGHT))

# define SLOTS_MASK             ((1 << NUM_CODES) - 1)
# define VALID_BITS_CHECKSUM    (1 << NUM_CODES)

# define CHEAT_ATTR_MARKED      0x80
# define CHEAT_ATTR_EXCLUDED    0x40
# define CHEAT_ATTR_FROM_SET    0x20
# define CHEAT_ATTR_MTX_RANGE1  0x10
# define CHEAT_ATTR_MTX_RANGE2  0x08
# define CHEAT_ATTR_SLOTS(attr) (((attr) & 7) + 1)

# define ROW_NONE 0
# define INVALID_INDEX 0xffff

u8 wait_for_any_button();
void display_error_message(const char *psz_message);
void main_window_display_codes();

enum CursorDir
{
    MOVE_LEFT,
    MOVE_RIGHT,
    MOVE_UP,
    MOVE_DOWN
};

enum MenuItem
{
    MENU_START_GAME,
    MENU_OPEN_DATABASE,
    MENU_SHOW_HEADER,
    MENU_ABOUT
};

enum UIMode
{
    MODE_MAIN_SCREEN,
    MODE_MENU,
    MODE_MESSAGE,
    MODE_ABOUT,
    MODE_GAMES_LIST,
    MODE_CHEATS_SELECT,
    MODE_ROM_INFO,
    MODE_SCREENSAVER
};

s32 g_screen_saver_time;
enum UIMode g_ui_mode;

struct BinaryCode g_bin_codes[NUM_CODES];
struct TextualCode g_text_codes[NUM_CODES];

struct MainScreen
{
    u8 cursor_animation_counter;
    u8 buttons_hold_counter;
    bool fix_checksum;
    struct CursorPos input_cursor;
    struct CursorPos editor_cursor;
} g_main_screen;


struct MenuWindow
{
    u8 item_index;
} g_menu_wnd;

#pragma pack(push,1)
struct MutExCodes
{
    u16 range1_begin;
    u16 range1_end;
    u16 range2_begin;
    u16 range2_end;
};

struct CodeSet
{
    u16 begin;
    u16 end;
};
#pragma pack(pop)

struct CheatsSelectWindow
{
    u16 toc_index; /* input */

    u16 cheats_count;
    u8 codesets_count; /* only one code from set is usable */
    u8 mutexcodes_count; /* mutually exclusive codes */
    bool has_mastercode;
    u8 revisions_count;
    u8 free_slots_count;
    u8 fs_available_slots;
    char **ppsz_cheats;
    char **ppsz_descriptions;
    u8 *pby_attributes;
    u8 selected_row; /* 1-based, 0 - none is selected */
    u16 first_row_index;
    bool master_code_marked;
    struct TextualCode master_code;
    struct MutExCodes *p_mutex_codes;
    struct CodeSet *p_code_sets;
} g_cheats_select_wnd;


struct GamesListWindow
{
    /* it is assumed that number of items in filtered view is lower or equal to number of window rows (i.e.no scroll) */
    bool filter_by_checksum;
    bool initialized;
    u16 *p_filtered_games_toc_indexes; /* array of TOC indexes for filtered games */
    char **ppsz_toc_games_list; /* array of pointers to game titles */
    u8 selected_row_num; /* 1-based, 0 - none is selected */
    u16 first_row_index; /* TOC index of first visible row */
    u8 filtered_games_count;

    /* scroll bar is visible only in full database view */
    u8 scroll_box_row; /* current row position of scroll bar's box */
    u16 scroll_bar_row_items; /* number of items per scroll box position (constant) */
} g_games_list_wnd;


struct RomInfo
{
    bool header_is_valid;
    bool hardware_error;
    u16 w_checksum;
    u32 rom_start_addr;
    u32 rom_end_addr;
    char sz_game_title1[26+1];
    char sz_game_title2[22+1];
    char sz_checksum[2+4+1]; /* 0xABCD */
    char sz_rom_size[10+6+1]; /* uint32 + " Bytes" */
    char sz_regions[12]; /* "Invalid (x)" */
    char sz_serial[14+1];
    char sz_copyright[16+1];
} g_rom_info;

struct ScreenSaverStar
{
    s32 next_event_counter;
    bool massive;
    char next_stage;
    u8 x;
    u8 y;
};

struct ScreenSaver
{
    struct ScreenSaverStar *p_stars;
    u8 update_list_size;
    u8 *p_update_list;
    enum UIMode prev_ui_mode;
} g_screen_saver;

static const char *MENU_ITEMS[MENU_WND_ITEMS_NUM] =
{
    "Start game",
    "Open database",
    "Show header",
    "About"
};

/* This is from SGDK tools.c, can't use it because of static variable. */
u16 g_randbase;

void set_random_seed(u16 seed)
{
    g_randbase = seed ^ 0xD94B;
}

u16 random()
{
    g_randbase ^= (g_randbase >> 5);
    g_randbase ^= (g_randbase << 9);
    g_randbase ^= (g_randbase >> 7);
    return g_randbase;
}

u16 fetch_word(u8 **pptr)
{
    u16 * ptr = (u16 *)(*pptr);
    u16 value = *ptr++;
    *pptr = (u8 *)ptr;
    return value;
}

u8 fetch_byte(u8 **pptr)
{
    return *(*pptr)++;
}

u16 fetch_compact_word(u8 **pptr)
{
    u16 result = fetch_byte(pptr);
    if (result < 0x80)
        return result;
    result <<= 8;
    result &= 0x7fff;
    result |= fetch_byte(pptr);
    return result;
}

/* memcmp not available in SGDK */
static int memcmp(const void *m1, const void *m2, uint16_t size)
{
    const char *p1 = (const char *)m1;
    const char *p2 = (const char *)m2;

    int dif = 0;
    for (uint16_t i = 0; i < size && !dif; i++)
        dif = p1[i] - p2[i];
    return dif;
}

char * dword_to_string(u32 value, char *buffer)
{
    char temp[10];
    int i = 0;
    do
    {
        temp[i++] = value % 10 + '0';
        value /= 10;
    }
    while (value);
    do
    {
        *buffer++ = temp[--i];
    }
    while (i);
    *buffer = 0;
    return buffer;
}

char * word_to_string(u16 value, char *buffer)
{
    char temp[8];
    int i = 0;
    do
    {
        temp[i++] = value % 10 + '0';
        value /= 10;
    }
    while (value);
    do
    {
        *buffer++ = temp[--i];
    }
    while (i);
    *buffer = 0;
    return buffer;
}

bool is_game_title_empty(const char *psz_title, int len)
{
    bool b_empty = true;
    for (int i = 0; i < len; i++)
    {
        char ch = psz_title[i];
        if (ch == 0)
            return b_empty;
        if (ch != ' ')
            return false;
    }
    return b_empty;
}

char * word_to_hex_string(u16 word, char *buffer)
{
    for ( int i = 0; i < 4; i++)
    {
        u8 nibble = (word >> (4*(3 - i))) & 0x0F;
        *buffer++ = nibble < 10 ? ('0' + nibble) : ('A' + nibble - 10);
    }
    return buffer;
}

void hex_word_to_string(u16 word, char * buffer)
{
    *buffer++ = '0';
    *buffer++ = 'x';
    word_to_hex_string(word, buffer);
}

void size_to_string(u32 size, char *buffer)
{
    buffer = dword_to_string(size, buffer);
    for (int i = 0; i < 7; i++)
        *buffer++ = " Bytes"[i];
}

char num_0_9_to_char(u8 value)
{
    static const char digits[] = {'0','1','2','3','4','5','6','7','8','9'};

    if (value < ARRAY_SIZE(digits))
        return digits[value];
    return '?';
}

char code_index_to_char(u8 index)
{
    return num_0_9_to_char(index+1);
}

bool is_valid_region_char(char ch)
{
    return (ch == 'E' || ch == 'J' || ch == 'U');
}

const char * regions_from_char(char value)
{
    switch (value)
    {
    case '0':
        return "Invalid (0)";
    case '1':
        return "J (1)";
    case '2':
        return "Invalid (2)";
    case '3':
        return "J (3)";
    case '4':
        return "U (4)";
    case '5':
        return "JU (5)";
    case '6':
        return "U (6)";
    case '7':
        return "JU (7)";
    case '8':
        return "E (8)";
    case '9':
        return "JE (9)";
    case 'A':
        return "E (A)";
    case 'B':
        return "JE (B)";
    case 'C':
        return "UE (C)";
    case 'D':
        return "JUE (D)";
    case 'E':
        return "UE (E)";
    case 'F':
        return "JUE (F)";
    default:
        return "Invalid";
    }
}

/* Returns index into 'codes_db_toc_lut' array for specified checksum.
 * If there are multiple matches, returns lowest index.
 * If checksum is not found, returns (-1).
 * Assumes the array is sorted ascending by checksum value. */
u16 lookup_checksum(u16 checksum)
{
    u16 begin = 0;
    u16 end = ARRAY_SIZE(codes_db_toc_lut)-1;

    while (begin < end)
    {
        u16 index = (end + begin) / 2;

        u16 code_checksum = codes_db_toc_lut[index].checksum;
        if (code_checksum == checksum)
        {
            begin = index;
            break;
        }
        if (index == begin)
        {
            begin = end;
            break;
        }
        if (code_checksum < checksum)
            begin = index;
        else
            end = index;
    }

    if (codes_db_toc_lut[begin].checksum != checksum)
        return (u16)-1;

    while (begin > 0)
    {
        if (codes_db_toc_lut[begin-1].checksum != checksum)
            break;
        begin--;
    }
    return begin;
}

u8 get_checksum_matches_count(u16 first_index, u16 checksum)
{
    if (first_index == (u16)-1)
        return 0;

    u16 max_index = ARRAY_SIZE(codes_db_toc_lut)-1;
    u8 count = 1;
    while (first_index < max_index)
    {
        if (codes_db_toc_lut[first_index+1].checksum != checksum)
            break;
        first_index++;
        count++;
    }
    return (count > GAMES_WND_LIST_ROWS ? GAMES_WND_LIST_ROWS : count);
}

void clear_codes()
{
    for (int i = 0; i < NUM_CODES; i++)
    {
        clear_textual_code(&g_text_codes[i]);
        clear_bin_code(&g_bin_codes[i]);
    }
}

void convert_bin_to_text_codes(u8 fs_valid_codes)
{
    for (u8 i = 0; i < NUM_CODES; i++)
    {
        struct BinaryCode* p_bin_code = g_bin_codes + i;
        struct TextualCode *p_text_code = g_text_codes + i;

        if ((fs_valid_codes & (1 << i)) && is_valid_bin_code(p_bin_code))
            bin2textual(p_bin_code, p_text_code);
        else
            clear_textual_code(p_text_code);
    }
}

bool convert_text_to_bin_codes(u8* p_fs_valid)
{
    *p_fs_valid = 0;

    for (u8 i = 0; i < NUM_CODES; i++)
    {
        if (is_empty_textual_code(g_text_codes + i))
            continue;
        if (textual2bin(g_text_codes + i, g_bin_codes + i))
            *p_fs_valid |= (1 << i);
        else
        {
            display_error_message("One or more codes is invalid");
            return false;
        }
    }

    for (u8 i = 0; i < NUM_CODES-1; i++)
    {
        if ((*p_fs_valid & (1 << i)) == 0)
            continue;
        u32 address = g_bin_codes[i].address;
        for (u8 k = i+1; k < NUM_CODES; k++)
        {
            if (address == g_bin_codes[k].address || (g_main_screen.fix_checksum && address == 0x18E))
            {
                display_error_message("Similar codes cannot be combined");
                return false;
            }
        }
    }

    return true;
}

void return_to_main_screen()
{
    clear_plane(PLANE_A);
    g_ui_mode = MODE_MAIN_SCREEN;
}

void handle_popup_window(u8 buttons)
{
    wait_for_any_button();

    hide_sprite(ID_SPRITE_LAMP);
    hide_sprite(ID_SPRITE_LAMP_MIRROR);

    return_to_main_screen();
}

/* number is [1..999] */
void cheats_select_draw_cheat_number(u16 value, char *buffer)
{
    char temp[8];
    int i = 0;
    do
    {
        temp[i++] = value % 10 + '0';
        value /= 10;
    }
    while (value);

    if (i < 3)
    {
        for (u8 k = 3; k > i; k--)
            *buffer++ = ' ';
    }
    do
    {
        *buffer++ = temp[--i];
    }
    while (i);
    *buffer = 0;
}

bool cheats_select_has_slots_for(const struct CheatsSelectWindow *ptr, u16 index)
{
    u8 free_slots = ptr->free_slots_count;
    if (ptr->has_mastercode && !ptr->master_code_marked)
        free_slots--;
    return (CHEAT_ATTR_SLOTS(ptr->pby_attributes[index]) <= free_slots);
}

u8 cheats_select_get_descr_color(const struct CheatsSelectWindow *ptr, u16 index)
{
    u8 attr = ptr->pby_attributes[index];

    if (attr & CHEAT_ATTR_MARKED)
        return COLOR_GOLD_ON_GRAY;
    if ((attr & CHEAT_ATTR_EXCLUDED) || !cheats_select_has_slots_for(ptr, index) )
        return COLOR_DARK_GRAY_ON_GRAY;
    return COLOR_WHITE_ON_GRAY;
}

void cheats_select_draw_ext_descr(const struct CheatsSelectWindow *ptr, u16 prev_index, u16 index, u8 color)
{
    const u8 line_width = CHEATS_WND_DESCR_COL_WIDTH;
    const u8 ext_line_width = CHEATS_WND_WIDTH-2;
    int prev_len = prev_index == (u16)-1 ? (line_width+1) : strlen(ptr->ppsz_descriptions[prev_index]);
    const char *psz_title = ptr->ppsz_descriptions[index];

    int len = strlen(psz_title);
    if (len > line_width)
    {
        draw_padded_string(psz_title+line_width-1, ext_line_width, CHEATS_WND_COL(1), CHEATS_WND_EXT_DESCR_ROW(1), PLANE_A, color);
        if (len > line_width+ext_line_width-1)
            draw_padded_string(psz_title+line_width+ext_line_width-2, ext_line_width, CHEATS_WND_COL(1),
                                CHEATS_WND_EXT_DESCR_ROW(2), PLANE_A, color);
        else
            draw_padded_string(" ", ext_line_width, CHEATS_WND_COL(1), CHEATS_WND_EXT_DESCR_ROW(2), PLANE_A, color);
    }
    else if (prev_len > line_width)
    {
        /* erase only */
        draw_padded_string(" ", ext_line_width, CHEATS_WND_COL(1), CHEATS_WND_EXT_DESCR_ROW(1), PLANE_A, color);
        draw_padded_string(" ", ext_line_width, CHEATS_WND_COL(1), CHEATS_WND_EXT_DESCR_ROW(2), PLANE_A, color);
    }
}

void cheats_select_draw_codes(const struct CheatsSelectWindow *ptr, u16 index)
{
    static const u8 rows[NUM_CODES] = { CHEATS_WND_CODES_ROW(1), CHEATS_WND_CODES_ROW(1), CHEATS_WND_CODES_ROW(1),
                                        CHEATS_WND_CODES_ROW(2), CHEATS_WND_CODES_ROW(2), CHEATS_WND_CODES_ROW(2)
                                      };
    static const u8 cols[NUM_CODES] = { CHEATS_WND_COL(4),
                                        CHEATS_WND_COL(4 + TEXTUAL_CODE_LEN + 3),
                                        CHEATS_WND_COL(4 + 2*(TEXTUAL_CODE_LEN + 3)),
                                        CHEATS_WND_COL(4),
                                        CHEATS_WND_COL(4 + TEXTUAL_CODE_LEN + 3),
                                        CHEATS_WND_COL(4 + 2*(TEXTUAL_CODE_LEN + 3)),
                                      };
    static const char empty_code[TEXTUAL_CODE_LEN+2] = {' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', '\0'};

    char buffer[TEXTUAL_CODE_LEN+2];

    if (ptr->has_mastercode)
    {
        code_to_string(ptr->master_code.text, buffer);
        draw_string(buffer,cols[0], rows[0], PLANE_A, COLOR_GOLD_ON_GRAY);
    }

    char *p_codes = ptr->ppsz_cheats[index];
    for (u8 i = ptr->has_mastercode ? 1 : 0; i < NUM_CODES; i++)
    {
        if (*p_codes == '\0')
        {
            draw_string(empty_code, cols[i], rows[i], PLANE_A, COLOR_WHITE_ON_GRAY);
            continue;
        }
        code_to_string(p_codes, buffer);
        draw_string(buffer, cols[i], rows[i], PLANE_A, COLOR_WHITE_ON_GRAY);
        p_codes += TEXTUAL_CODE_LEN;
    }
}

void cheats_select_draw_usage(const struct CheatsSelectWindow *ptr, u16 index)
{
    char buffer[5];
    buffer[0] = num_0_9_to_char(ptr->free_slots_count);
    buffer[1] = '/';
    buffer[2] = num_0_9_to_char(NUM_CODES);
    buffer[3] = '\0';
    draw_string(buffer, CHEATS_WND_COL(14), CHEATS_WND_ROW(1), PLANE_A, COLOR_BLACK_ON_GRAY);

    u8 n_code_slots = CHEAT_ATTR_SLOTS(ptr->pby_attributes[index]);
    buffer[0] = num_0_9_to_char(n_code_slots);
    if (ptr->has_mastercode)
    {
        buffer[1] = '(';
        buffer[2] = num_0_9_to_char(n_code_slots+1);
        buffer[3] = ')';
        buffer[4] = '\0';
    }
    else
        buffer[1] = '\0';
    draw_string(buffer, CHEATS_WND_COL(31), CHEATS_WND_ROW(1), PLANE_A, COLOR_BLACK_ON_GRAY);
}

void cheats_select_draw_selection_mark(const struct CheatsSelectWindow *ptr, u16 index)
{
    char ch;
    u8 color;
    u8 attrib = ptr->pby_attributes[index];
    if (attrib & CHEAT_ATTR_MARKED)
    {
        ch = '*';
        color = COLOR_GOLD_ON_GRAY;
    }
    else if (attrib & CHEAT_ATTR_EXCLUDED)
    {
        ch = 'E';
        color = COLOR_DARK_GRAY_ON_GRAY;
    }
    else if (!cheats_select_has_slots_for(ptr, index))
    {
        ch = 'X';
        color = COLOR_DARK_GRAY_ON_GRAY;
    }
    else
    {
        ch = ' ';
        color = COLOR_WHITE_ON_GRAY;
    }

    draw_char(ch, CHEATS_WND_COL(5), CHEATS_WND_LIST_ROW(index - ptr->first_row_index + 1), PLANE_A, color);
}

void cheats_select_draw(const struct CheatsSelectWindow *ptr)
{
    const u8 line_width = CHEATS_WND_DESCR_COL_WIDTH;
    u16 index = ptr->first_row_index;
    char sz_number[8];
    for (u8 i = 1; i <= CHEATS_WND_LIST_ROWS; i++, index++)
    {
        cheats_select_draw_cheat_number(index+1, sz_number);
        draw_string(sz_number, CHEATS_WND_COL(1), CHEATS_WND_LIST_ROW(i), PLANE_A, COLOR_WHITE_ON_GRAY);
        if (index > ptr->cheats_count-1)
        {
            draw_padded_string(" ", line_width, CHEATS_WND_COL_DESCR, CHEATS_WND_LIST_ROW(i),
                               PLANE_A, COLOR_WHITE_ON_GRAY);
            continue;
        }

        u8 color = cheats_select_get_descr_color(ptr, index);
        draw_padded_string(ptr->ppsz_descriptions[index], line_width, CHEATS_WND_COL_DESCR, CHEATS_WND_LIST_ROW(i), PLANE_A,
                           (i == ptr->selected_row ? COLOR_WHITE_ON_BLACK : color));
        if (i == ptr->selected_row)
        {
            cheats_select_draw_ext_descr(ptr, -1, index, color);
            cheats_select_draw_codes(ptr, index);
            cheats_select_draw_usage(ptr, index);
        }

        cheats_select_draw_selection_mark(ptr, index);
    }
}

void cheats_select_draw_cursor(const struct CheatsSelectWindow *ptr, u8 prev_row)
{
    const u8 new_row = ptr->selected_row;
    const u8 line_width = CHEATS_WND_DESCR_COL_WIDTH;

    u16 prevIndex = prev_row + ptr->first_row_index-1;
    u8 color = cheats_select_get_descr_color(ptr, prevIndex);
    draw_padded_string(ptr->ppsz_descriptions[prevIndex], line_width, CHEATS_WND_COL_DESCR, CHEATS_WND_LIST_ROW(prev_row),
                       PLANE_A, color);
    u16 index = new_row + ptr->first_row_index-1;

    draw_padded_string(ptr->ppsz_descriptions[index], line_width, CHEATS_WND_COL_DESCR, CHEATS_WND_LIST_ROW(new_row),
                       PLANE_A, COLOR_WHITE_ON_BLACK);
    cheats_select_draw_ext_descr(ptr, prevIndex, index, cheats_select_get_descr_color(ptr, index));
    cheats_select_draw_codes(ptr, index);
    cheats_select_draw_usage(ptr, index);
}

u8 cheats_select_find_code_set(const struct CheatsSelectWindow *ptr, u16 index)
{
    for (u8 i = 0; i < ptr->codesets_count; i++)
    {
        const struct CodeSet *p_set = ptr->p_code_sets + i;
        if (index >= p_set->begin && index <= p_set->end)
            return i;
    }
    return (u8)-1;
}

u8 cheats_select_find_mutex_code(const struct CheatsSelectWindow *ptr, u16 index)
{
    for (u8 i = 0; i < ptr->mutexcodes_count; i++)
    {
        const struct MutExCodes *p_codes = ptr->p_mutex_codes + i;
        if ((index >= p_codes->range1_begin && index <= p_codes->range1_end) ||
                (index >= p_codes->range2_begin && index <= p_codes->range2_end) )
            return i;
    }
    return (u8)-1;
}

void cheats_select_exclude_other_range(struct CheatsSelectWindow *ptr, const struct MutExCodes *p_codes, u8 attrib, bool exclude)
{
    u16 begin = 0, end = 0;

    if (attrib & CHEAT_ATTR_MTX_RANGE2)
    {
        begin = p_codes->range1_begin;
        end = p_codes->range1_end;
    }
    else if (attrib & CHEAT_ATTR_MTX_RANGE1)
    {
        begin = p_codes->range2_begin;
        end = p_codes->range2_end;
    }
    if (exclude)
    {
        for (u16 i = begin; i <= end; i++)
            ptr->pby_attributes[i] |= CHEAT_ATTR_EXCLUDED;
    }
    else
    {
        for (u16 i = begin; i <= end; i++)
            ptr->pby_attributes[i] &= ~CHEAT_ATTR_EXCLUDED;
    }
}

void cheats_select_handle_code_groups(struct CheatsSelectWindow *ptr, u16 index)
{
    u8 attrib = ptr->pby_attributes[index];

    if (attrib & CHEAT_ATTR_FROM_SET)
    {
        u8 set_index = cheats_select_find_code_set(ptr, index);
        if (set_index != (u8)-1)
        {
            const struct CodeSet *p_set = ptr->p_code_sets + set_index;

            for (u16 i = p_set->begin; i <= p_set->end; i++)
            {
                if (index == i)
                    continue;
                if (attrib & CHEAT_ATTR_MARKED)
                    ptr->pby_attributes[i] |= CHEAT_ATTR_EXCLUDED;
                else
                    ptr->pby_attributes[i] &= ~CHEAT_ATTR_EXCLUDED;
            }
        }
    }

    if (attrib & (CHEAT_ATTR_MTX_RANGE1|CHEAT_ATTR_MTX_RANGE2))
    {
        u8 mutex_index = cheats_select_find_mutex_code(ptr, index);
        if (mutex_index != (u8)-1)
        {
            const struct MutExCodes * p_codes = ptr->p_mutex_codes + mutex_index;

            u16 begin = 0, end = 0;
            if (attrib & CHEAT_ATTR_MARKED)
                cheats_select_exclude_other_range(ptr, p_codes, attrib, true);
            else
            {
                if (attrib & CHEAT_ATTR_MTX_RANGE2)
                {
                    begin = p_codes->range2_begin;
                    end = p_codes->range2_end;
                }
                else if (attrib & CHEAT_ATTR_MTX_RANGE1)
                {
                    begin = p_codes->range1_begin;
                    end = p_codes->range1_end;
                }
                bool range_free = true;
                for (u16 i = begin; i <= end; i++)
                {
                    if (ptr->pby_attributes[i] & CHEAT_ATTR_MARKED)
                    {
                        range_free = false;
                        break;
                    }
                }
                if (range_free)
                    cheats_select_exclude_other_range(ptr, p_codes, attrib, false);
            }
        }
    }
}

void cheats_select_mark_cheat(struct CheatsSelectWindow *ptr)
{
    u16 index = ptr->selected_row - 1 + ptr->first_row_index;
    u8 attrib = ptr->pby_attributes[index];

    if (attrib & CHEAT_ATTR_MARKED)
    {
        /* remove mark */
        ptr->pby_attributes[index] &= ~CHEAT_ATTR_MARKED;
        ptr->free_slots_count += CHEAT_ATTR_SLOTS(attrib);
        if (ptr->has_mastercode)
        {
            bool b_marked_any_cheats = false;
            for (u16 i = 0; i < ptr->cheats_count; i++)
            {
                if (ptr->pby_attributes[i] & CHEAT_ATTR_MARKED)
                {
                    b_marked_any_cheats = true;
                    break;
                }
            }
            if (!b_marked_any_cheats && ptr->master_code_marked)
            {
                ptr->master_code_marked = false;
                ptr->free_slots_count++;
            }
        }
    }
    else
    {
        /* mark if possible */
        if (!cheats_select_has_slots_for(ptr, index) || (attrib & CHEAT_ATTR_EXCLUDED))
            return;
        ptr->free_slots_count -= CHEAT_ATTR_SLOTS(attrib);
        if (ptr->has_mastercode && !ptr->master_code_marked)
        {
            ptr->free_slots_count--;
            ptr->master_code_marked = true;
        }
        ptr->pby_attributes[index] |= CHEAT_ATTR_MARKED;
    }

    cheats_select_handle_code_groups(ptr, index);
    cheats_select_draw(ptr);
}

u8 cheats_select_get_next_available_slot(struct CheatsSelectWindow *ptr)
{
    u8 fs_slots = ptr->fs_available_slots;
    if (fs_slots == 0)
        return (u8)-1;

    u8 i = 0;
    while ((fs_slots & 1) == 0)
    {
        fs_slots >>= 1;
        i++;
    }
    ptr->fs_available_slots &= ~(1 << i);
    return i;
}

void cheats_select_apply_marked_cheats(struct CheatsSelectWindow *ptr)
{
    if (ptr->has_mastercode && ptr->master_code_marked)
    {
        u8 index = cheats_select_get_next_available_slot(ptr);
        if (index >= NUM_CODES)
            return;
        g_text_codes[index] = ptr->master_code;
    }

    for (u16 i = 0; i < ptr->cheats_count; i++)
    {
        if (!(ptr->pby_attributes[i] & CHEAT_ATTR_MARKED))
            continue;

        u8 cheat_slots = CHEAT_ATTR_SLOTS(ptr->pby_attributes[i]);
        const char *psz_cheat = ptr->ppsz_cheats[i];
        for (u8 k = 0; k < cheat_slots; k++)
        {
            u8 index = cheats_select_get_next_available_slot(ptr);
            if (index >= NUM_CODES)
                return;

            memcpy(g_text_codes[index].text, psz_cheat + k * TEXTUAL_CODE_LEN, TEXTUAL_CODE_LEN);
        }
    }

    u8 index = cheats_select_get_next_available_slot(ptr);
    while (index < NUM_CODES)
    {
        clear_textual_code(&g_text_codes[index]);
        index = cheats_select_get_next_available_slot(ptr);
    }
}

void cheats_select_move_cursor_up(struct CheatsSelectWindow *ptr, u8 n_rows)
{
    u8 prev_row = ptr->selected_row;

    bool wrap_around = false;
    if (ptr->selected_row == 1)
    {
        if (ptr->first_row_index > 0)
        {
            if (ptr->first_row_index > n_rows)
                ptr->first_row_index -= n_rows;
            else
                ptr->first_row_index = 0;
        }
        else if (ptr->cheats_count > CHEATS_WND_LIST_ROWS)
        {
            ptr->first_row_index = ptr->cheats_count - CHEATS_WND_LIST_ROWS;
            ptr->selected_row = CHEATS_WND_LIST_ROWS;
            wrap_around = true;
        }
    }
    else
    {
        if (n_rows > 1)
            ptr->selected_row = 1;
        else
            ptr->selected_row--;
    }

    if (prev_row == ptr->selected_row || wrap_around)
        cheats_select_draw(ptr); /* full redraw */
    else
        cheats_select_draw_cursor(ptr, prev_row);
}

void cheats_select_move_cursor_down(struct CheatsSelectWindow *ptr, u8 n_rows)
{
    u8 prev_row = ptr->selected_row;

    bool wrap_around = false;
    if (ptr->selected_row == CHEATS_WND_LIST_ROWS)
    {
        if (ptr->cheats_count != CHEATS_WND_LIST_ROWS)
        {
            s16 max_index = g_cheats_select_wnd.cheats_count - CHEATS_WND_LIST_ROWS;
            if (ptr->first_row_index < max_index)
            {
                if (ptr->first_row_index + n_rows < max_index)
                    ptr->first_row_index += n_rows;
                else
                    ptr->first_row_index = max_index;
            }
            else
            {
                ptr->first_row_index = 0;
                ptr->selected_row = 1;
                wrap_around = true;
            }
        }
    }
    else
    {
        if (n_rows > 1)
            ptr->selected_row = ptr->cheats_count > CHEATS_WND_LIST_ROWS ? CHEATS_WND_LIST_ROWS : ptr->cheats_count;
        else if (ptr->selected_row < ptr->cheats_count)
            ptr->selected_row++;
    }

    if (prev_row == ptr->selected_row || wrap_around)
        cheats_select_draw(ptr);
    else
        cheats_select_draw_cursor(ptr,prev_row);
}

void cheats_select_move_cursor_home(struct CheatsSelectWindow *ptr)
{
    u8 prev_row = ptr->selected_row;
    u16 prev_index = ptr->first_row_index;

    ptr->selected_row = 1;
    ptr->first_row_index = 0;

    if (prev_index != ptr->first_row_index)
        cheats_select_draw(ptr); /* full redraw */
    else if (prev_row != ptr->selected_row)
        cheats_select_draw_cursor(ptr, prev_row);
}

void cheats_select_move_cursor_end(struct CheatsSelectWindow *ptr)
{
    u8 prev_row = ptr->selected_row;
    u8 prev_index = ptr->first_row_index;

    if (ptr->cheats_count > CHEATS_WND_LIST_ROWS)
        ptr->first_row_index = g_cheats_select_wnd.cheats_count - CHEATS_WND_LIST_ROWS;
    else
        ptr->first_row_index = 0;

    ptr->selected_row = ptr->cheats_count > CHEATS_WND_LIST_ROWS ? CHEATS_WND_LIST_ROWS : ptr->cheats_count;

    if (prev_index != ptr->first_row_index)
        cheats_select_draw(ptr); /* full redraw */
    else if (prev_row != ptr->selected_row)
        cheats_select_draw_cursor(ptr, prev_row);
}

void cheats_select_return_to_main_screen()
{
    pop_memory();
    pop_memory();
    pop_memory();
    pop_memory();
    main_window_display_codes();
    return_to_main_screen();
}

void handle_cheats_select_window(u8 buttons)
{
    if (IS_DOWN(buttons, BUTTON_MASK_C))
    {
        cheats_select_return_to_main_screen();
        return;
    }

    struct CheatsSelectWindow * ptr = &g_cheats_select_wnd;
    if (IS_DOWN(buttons, BUTTON_MASK_A))
    {
        cheats_select_mark_cheat(ptr);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_START))
    {
        cheats_select_apply_marked_cheats(ptr);
        cheats_select_return_to_main_screen();
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_UP))
    {
        cheats_select_move_cursor_up(ptr, IS_DOWN(buttons, BUTTON_MASK_B) ? CHEATS_WND_LIST_ROWS : 1);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_DOWN))
    {
        cheats_select_move_cursor_down(ptr, IS_DOWN(buttons, BUTTON_MASK_B) ? CHEATS_WND_LIST_ROWS : 1);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_LEFT))
    {
        /* home */
        cheats_select_move_cursor_home(ptr);
        return;
    }
    if (IS_DOWN(buttons, BUTTON_MASK_RIGHT))
    {
        /* end */
        cheats_select_move_cursor_end(ptr);
        return;
    }
}

void cheats_select_synchronize_codes(struct CheatsSelectWindow *ptr)
{
    ptr->free_slots_count = 0;

    for (u8 i = 0; i < NUM_CODES; i++)
    {
        if (is_empty_textual_code(&g_text_codes[i]))
        {
            ptr->free_slots_count++;
            ptr->fs_available_slots |= (1 << i);
            continue;
        }
        if (ptr->has_mastercode && is_equal_textual(&g_text_codes[i], &ptr->master_code))
        {
            ptr->master_code_marked = true;
            ptr->fs_available_slots |= (1 << i);
        }
    }

    if (ptr->has_mastercode && !ptr->master_code_marked)
        return;

    for (u16 k = 0; k < ptr->cheats_count; k++)
    {
        if ((ptr->fs_available_slots & SLOTS_MASK) == SLOTS_MASK)
            break;

        const char *psz_cheat = ptr->ppsz_cheats[k];
        u8 cheat_slots = CHEAT_ATTR_SLOTS(ptr->pby_attributes[k]);
        u8 found_slots = 0;
        u8 found_mask = 0;
        for (u8 j = 0; j < cheat_slots; j++)
        {
            struct TextualCode code;
            memcpy(code.text, psz_cheat + j * TEXTUAL_CODE_LEN, TEXTUAL_CODE_LEN);
            for (u8 i = 0; i < NUM_CODES; i++)
            {
                struct TextualCode *p_code = &g_text_codes[i];
                if (ptr->fs_available_slots & (1 << i))
                    continue;
                if (is_equal_textual(p_code, &code))
                {
                    found_slots++;
                    found_mask |= (1 << i);
                    break;
                }
            }
        }
        if (found_slots == cheat_slots)
        {
            ptr->fs_available_slots |= found_mask;
            ptr->pby_attributes[k] |= CHEAT_ATTR_MARKED;
            cheats_select_handle_code_groups(ptr, k);
        }
    }
}

void display_cheats_select_window(u16 toc_index)
{
    memset(&g_cheats_select_wnd, 0, sizeof(g_cheats_select_wnd));
    g_cheats_select_wnd.toc_index = toc_index;

    g_ui_mode = MODE_CHEATS_SELECT;
    draw_window(NULL, 0, CHEATS_WND_LEFT, CHEATS_WND_TOP, CHEATS_WND_WIDTH, CHEATS_WND_HEIGHT, COLOR_WHITE_ON_GRAY, PLANE_A|STYLE_THICK_BORDER);

    /* draw header */
    draw_string("Free slots:    , cheat uses: ", CHEATS_WND_COL(2), CHEATS_WND_ROW(1), PLANE_A,COLOR_WHITE_ON_GRAY);

    /* draw 3 horizontal separators */
    draw_char(CHAR_V_BORDER_D_L_CORNER_S, CHEATS_WND_LEFT, CHEATS_WND_ROW(2), PLANE_A,COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_V_BORDER_D_R_CORNER_S, CHEATS_WND_RIGHT, CHEATS_WND_ROW(2), PLANE_A,COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_V_BORDER_D_L_CORNER_S, CHEATS_WND_LEFT, CHEATS_WND_ROW(10), PLANE_A,COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_V_BORDER_D_R_CORNER_S, CHEATS_WND_RIGHT, CHEATS_WND_ROW(10), PLANE_A,COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_V_BORDER_D_L_CORNER_S, CHEATS_WND_LEFT, CHEATS_WND_ROW(7), PLANE_A,COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_V_BORDER_D_R_CORNER_S, CHEATS_WND_RIGHT, CHEATS_WND_ROW(7), PLANE_A,COLOR_WHITE_ON_GRAY);
    for (u8 x = CHEATS_WND_LEFT + FONT_WIDTH; x < CHEATS_WND_RIGHT; x += FONT_WIDTH)
    {
        draw_char(CHAR_H_BORDER_S, x, CHEATS_WND_ROW(2), PLANE_A, COLOR_WHITE_ON_GRAY);
        draw_char(CHAR_H_BORDER_S, x, CHEATS_WND_ROW(10), PLANE_A, COLOR_WHITE_ON_GRAY);
        draw_char(CHAR_H_BORDER_S, x, CHEATS_WND_ROW(7), PLANE_A, COLOR_WHITE_ON_GRAY);
    }

    /* draw 2 vertical list separators */
    for (u8 row = 3; row < 7; row++)
    {
        draw_char(CHAR_V_BORDER_S, CHEATS_WND_COL(4), CHEATS_WND_ROW(row), PLANE_A, COLOR_WHITE_ON_GRAY);
        draw_char(CHAR_V_BORDER_S, CHEATS_WND_COL(6), CHEATS_WND_ROW(row), PLANE_A, COLOR_WHITE_ON_GRAY);
    }
    draw_char(CHAR_H_BORDER_S_T_CORNER_S, CHEATS_WND_COL(4), CHEATS_WND_ROW(7), PLANE_A, COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_H_BORDER_S_T_CORNER_S, CHEATS_WND_COL(6), CHEATS_WND_ROW(7), PLANE_A, COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_H_BORDER_S_B_CORNER_S, CHEATS_WND_COL(4), CHEATS_WND_ROW(2), PLANE_A, COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_H_BORDER_S_B_CORNER_S, CHEATS_WND_COL(6), CHEATS_WND_ROW(2), PLANE_A, COLOR_WHITE_ON_GRAY);

    u8* ptr = get_free_buffer();
    aplib_unpack(codes_db_toc[toc_index].p_data, ptr);

    /* read flags (1 Byte) */
    u8 flags = fetch_byte(&ptr);
    g_cheats_select_wnd.has_mastercode = flags & 1;
    g_cheats_select_wnd.mutexcodes_count = (flags >> 1) & 7;
    g_cheats_select_wnd.codesets_count = (flags >> 4) & 0x0f;

    /* read cheats count (1-2 Bytes) */
    g_cheats_select_wnd.cheats_count = fetch_compact_word(&ptr);

    /* read revisions count (1 Byte) */
    g_cheats_select_wnd.revisions_count = fetch_byte(&ptr);

    /* read mutually exclusive codes (0+ Bytes) */
    if (g_cheats_select_wnd.mutexcodes_count > 0)
    {
        g_cheats_select_wnd.p_mutex_codes = (struct MutExCodes *)ptr;
        ptr += sizeof(struct MutExCodes) * g_cheats_select_wnd.mutexcodes_count;
    }

    /* read code sets (0+ Bytes) */
    if (g_cheats_select_wnd.codesets_count > 0)
    {
        g_cheats_select_wnd.p_code_sets = (struct CodeSet *)ptr;
        ptr += sizeof(struct CodeSet) * g_cheats_select_wnd.codesets_count;
    }

    /* save pointer to descriptions and skip the block */
    char *p_descriptions = (char *)ptr;
    for (u16 i = 0; i < g_cheats_select_wnd.cheats_count; i++)
        ptr += strlen((const char*)ptr) + 1;

    /* save pointer to first revision's cheats and skip to current revision */
    char *p_revision_cheats = (char *)ptr;
    for (u8 i = 0; i < codes_db_toc[toc_index].rev; i++)
    {
        for (u16 k = 0; k < g_cheats_select_wnd.cheats_count; k++)
            ptr += strlen((const char*)ptr) + 1;
    }

    if (p_revision_cheats != (char *)ptr)
    {
        /* current revision is not the first one, copy it over first one */
        u8 * p_dest = (u8*)p_revision_cheats;
        for (u16 i = 0; i < g_cheats_select_wnd.cheats_count; i++)
            while ((*p_dest++ = *ptr++));
    }
    else
    {
        /* current revision is the first one, skip it */
        for (u16 i = 0; i < g_cheats_select_wnd.cheats_count; i++)
            ptr += strlen((const char*)ptr) + 1;
    }

    /* master code always goes first if it's present */
    if (g_cheats_select_wnd.has_mastercode)
    {
        for (u8 i = 0; i < TEXTUAL_CODE_LEN; i++)
            g_cheats_select_wnd.master_code.text[i] = *p_revision_cheats++;
        p_revision_cheats++; /* skip ending zero */
        g_cheats_select_wnd.cheats_count--;
    }

    push_memory(ptr-(u8*)get_free_buffer());

    /* create array of pointers to descriptions */
    g_cheats_select_wnd.ppsz_descriptions = (char **)push_memory(g_cheats_select_wnd.cheats_count * sizeof(char *));

    /* create array of pointers to cheat codes */
    g_cheats_select_wnd.ppsz_cheats = (char **)push_memory(g_cheats_select_wnd.cheats_count * sizeof(char *));

    /* create array of pointers to attributes */
    g_cheats_select_wnd.pby_attributes = (u8 *)push_memory(g_cheats_select_wnd.cheats_count);

    for (u16 i = 0; i < g_cheats_select_wnd.cheats_count; i++)
    {
        g_cheats_select_wnd.ppsz_descriptions[i] = p_descriptions;
        p_descriptions += strlen((const char*)p_descriptions) + 1;

        g_cheats_select_wnd.ppsz_cheats[i] = p_revision_cheats;
        u16 len = strlen((const char*)p_revision_cheats);
        p_revision_cheats += (len + 1);
        g_cheats_select_wnd.pby_attributes[i] = len / TEXTUAL_CODE_LEN - 1;
    }

    for (u8 i = 0; i < g_cheats_select_wnd.codesets_count; i++)
    {
        const struct CodeSet *p_set = g_cheats_select_wnd.p_code_sets + i;
        for (u16 index = p_set->begin; index <= p_set->end; index++)
            g_cheats_select_wnd.pby_attributes[index] |= CHEAT_ATTR_FROM_SET;
    }

    for (u8 i = 0; i < g_cheats_select_wnd.mutexcodes_count; i++)
    {
        const struct MutExCodes *p_codes = g_cheats_select_wnd.p_mutex_codes + i;
        for (u16 index = p_codes->range1_begin; index <= p_codes->range1_end; index++)
            g_cheats_select_wnd.pby_attributes[index] |= CHEAT_ATTR_MTX_RANGE1;
        for (u16 index = p_codes->range2_begin; index <= p_codes->range2_end; index++)
            g_cheats_select_wnd.pby_attributes[index] |= CHEAT_ATTR_MTX_RANGE2;
    }

    g_cheats_select_wnd.first_row_index = 0;
    g_cheats_select_wnd.selected_row = 1;
    cheats_select_synchronize_codes(&g_cheats_select_wnd);
    wait_for_vblank();
    cheats_select_draw(&g_cheats_select_wnd);
}

void games_list_unpack_game_titles(struct GamesListWindow *ptr)
{
    if (ptr->ppsz_toc_games_list)
        return;

    ptr->ppsz_toc_games_list = (char **)push_memory(NUM_OF_GAMES * sizeof(char*));

    char *psz_titles = get_free_buffer();
    aplib_unpack(codes_db_titles, (u8*)psz_titles);
    u16 size = fetch_word((u8**)&psz_titles);

    char **toc = ptr->ppsz_toc_games_list;
    for (int i = 0; i < NUM_OF_GAMES; i++)
    {
        *toc++ = psz_titles;
        psz_titles += (strlen(psz_titles) + 1);
    }

    push_memory(size);
}

void games_list_draw_filter_mark(bool b_filter)
{
    draw_char((b_filter ? CHAR_CHECK_MARK : ' '), GAMES_WND_COL(2), GAMES_WND_ROW(1), PLANE_A, COLOR_WHITE_ON_GRAY);
}

void games_list_draw_scroll_bar(struct GamesListWindow *ptr)
{
    draw_char(CHAR_UP_ARROW, GAMES_WND_COL_SBAR, GAMES_WND_ROW(3), PLANE_A, COLOR_GRAY_ON_WHITE);
    draw_char(CHAR_DOWN_ARROW, GAMES_WND_COL_SBAR, GAMES_WND_ROW(9), PLANE_A, COLOR_GRAY_ON_WHITE);

    for (u8 row = GAMES_WND_SCROLL_FIRST_ROW; row < GAMES_WND_LIST_ROWS; row++)
        draw_char(CHAR_CHECKER_PATTERN, GAMES_WND_COL_SBAR, GAMES_WND_LIST_ROW(row), PLANE_A, COLOR_WHITE_ON_GRAY);

    draw_char(CHAR_EMPTY, GAMES_WND_COL_SBAR, GAMES_WND_LIST_ROW(ptr->scroll_box_row), PLANE_A, COLOR_GRAY_ON_WHITE);
}

void games_list_update_scroll_bar(struct GamesListWindow *ptr, u16 first_row_index)
{
    u8 new_row_pos = GAMES_WND_SCROLL_FIRST_ROW + first_row_index / ptr->scroll_bar_row_items;

    if (ptr->scroll_box_row == new_row_pos)
        return;

    draw_char(CHAR_CHECKER_PATTERN, GAMES_WND_COL_SBAR, GAMES_WND_LIST_ROW(ptr->scroll_box_row), PLANE_A, COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_EMPTY, GAMES_WND_COL_SBAR, GAMES_WND_LIST_ROW(new_row_pos), PLANE_A, COLOR_GRAY_ON_WHITE);

    ptr->scroll_box_row = new_row_pos;
}

void games_list_draw_list(const struct GamesListWindow *ptr)
{
    if (ptr->filter_by_checksum)
    {
        const u8 line_width = GAMES_WND_LIST_WIDTH;
        if (ptr->filtered_games_count == 0)
        {
            draw_padded_string("* No records found! *", line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(1), PLANE_A, COLOR_WHITE_ON_RED);
            for (u8 i = 2; i <= GAMES_WND_LIST_ROWS; i++)
            {
                draw_padded_string(" ", line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(i), PLANE_A, COLOR_WHITE_ON_GRAY);
            }
            return;
        }

        for (u8 i = 1; i <= GAMES_WND_LIST_ROWS; i++)
        {
            if ( i > ptr->filtered_games_count )
            {
                draw_padded_string(" ", line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(i), PLANE_A, COLOR_WHITE_ON_GRAY);
                continue;
            }
            draw_padded_string(ptr->ppsz_toc_games_list[ptr->p_filtered_games_toc_indexes[i-1]], line_width, GAMES_WND_COL(1),
                                GAMES_WND_LIST_ROW(i), PLANE_A, (i == ptr->selected_row_num ? COLOR_WHITE_ON_BLACK : COLOR_WHITE_ON_GRAY));
        }
    }
    else
    {
        const u8 line_width = GAMES_WND_LIST_WIDTH-1;
        u16 index = ptr->first_row_index;
        for (u8 i = 1; i <= GAMES_WND_LIST_ROWS; i++, index++)
        {
            if (index > NUM_OF_GAMES-1)
            {
                draw_padded_string(" ", line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(i), PLANE_A, COLOR_WHITE_ON_GRAY);
                continue;
            }

            draw_padded_string(ptr->ppsz_toc_games_list[index], line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(i),
                               PLANE_A, (i == ptr->selected_row_num ? COLOR_WHITE_ON_BLACK : COLOR_WHITE_ON_GRAY));
        }
    }
}

/* Returns INVALID_INDEX if nothing is selected. */
u16 games_list_get_selected_toc_index(const struct GamesListWindow *ptr)
{
    if (ptr->filter_by_checksum)
    {
        if( ptr->filtered_games_count == 0)
            return INVALID_INDEX;
        return ptr->p_filtered_games_toc_indexes[ptr->selected_row_num-1];
    }

    return (ptr->selected_row_num-1) + ptr->first_row_index;
}

void games_list_draw_cursor(const struct GamesListWindow *ptr, u8 prev_row)
{
    const u8 new_row = ptr->selected_row_num;
    if (ptr->filter_by_checksum)
    {
        const u8 line_width = GAMES_WND_LIST_WIDTH;
        const char* title = ptr->ppsz_toc_games_list[ptr->p_filtered_games_toc_indexes[prev_row - 1]];
        draw_padded_string(title, line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(prev_row), PLANE_A, COLOR_WHITE_ON_GRAY);
        title = ptr->ppsz_toc_games_list[ptr->p_filtered_games_toc_indexes[new_row - 1]];
        draw_padded_string(title, line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(new_row), PLANE_A, COLOR_WHITE_ON_BLACK);
    }
    else
    {
        const u8 line_width = GAMES_WND_LIST_WIDTH-1;
        const char* title = ptr->ppsz_toc_games_list[prev_row+ptr->first_row_index-1];
        draw_padded_string(title, line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(prev_row), PLANE_A, COLOR_WHITE_ON_GRAY);
        title = ptr->ppsz_toc_games_list[new_row + ptr->first_row_index - 1];
        draw_padded_string(title, line_width, GAMES_WND_COL(1), GAMES_WND_LIST_ROW(new_row), PLANE_A, COLOR_WHITE_ON_BLACK);
    }
}

void games_list_move_cursor_up(struct GamesListWindow *ptr, u8 n_rows)
{
    u8 prev_row = ptr->selected_row_num;

    if (ptr->filter_by_checksum)
    {
        if (prev_row <= 1)
            return;
        if (n_rows > 1)
            ptr->selected_row_num = 1;
        else
            ptr->selected_row_num--;

        games_list_draw_cursor(ptr,prev_row);
        return;
    }

    bool wrap_around = false;
    if (ptr->selected_row_num == 1)
    {
        if (ptr->first_row_index > 0)
        {
            if (ptr->first_row_index > n_rows)
                ptr->first_row_index -= n_rows;
            else
                ptr->first_row_index = 0;
        }
        else
        {
            ptr->first_row_index = NUM_OF_GAMES - GAMES_WND_LIST_ROWS;
            ptr->selected_row_num = GAMES_WND_LIST_ROWS;
            wrap_around = true;
        }
    }
    else
    {
        if (n_rows > 1)
            ptr->selected_row_num = 1;
        else
            ptr->selected_row_num--;
    }

    if (prev_row == ptr->selected_row_num || wrap_around)
        games_list_draw_list(ptr); /* full redraw */
    else
        games_list_draw_cursor(ptr, prev_row);
    games_list_update_scroll_bar(ptr, ptr->first_row_index);
}

void games_list_move_cursor_down(struct GamesListWindow *ptr, u8 n_rows)
{
    u8 prev_row = ptr->selected_row_num;

    if (ptr->filter_by_checksum)
    {
        if (prev_row >= ptr->filtered_games_count)
            return;
        if (n_rows > 1)
            ptr->selected_row_num = ptr->filtered_games_count;
        else
            ptr->selected_row_num++;

        games_list_draw_cursor(ptr,prev_row);
        return;
    }

    bool wrap_around = false;
    if (ptr->selected_row_num == GAMES_WND_LIST_ROWS)
    {
        s16 max_index = NUM_OF_GAMES - GAMES_WND_LIST_ROWS;
        if (ptr->first_row_index < max_index)
        {
            if (ptr->first_row_index + n_rows < max_index)
                ptr->first_row_index += n_rows;
            else
                ptr->first_row_index = max_index;
        }
        else
        {
            ptr->first_row_index = 0;
            ptr->selected_row_num = 1;
            wrap_around = true;
        }
    }
    else
    {
        if (n_rows > 1)
            ptr->selected_row_num = GAMES_WND_LIST_ROWS;
        else
            ptr->selected_row_num++;
    }

    if (prev_row == ptr->selected_row_num || wrap_around)
        games_list_draw_list(ptr);
    else
        games_list_draw_cursor(ptr,prev_row);
    games_list_update_scroll_bar(ptr, ptr->first_row_index);
}

void games_list_switch_filter_mode(struct GamesListWindow *ptr)
{
    ptr->filter_by_checksum = !ptr->filter_by_checksum;

    games_list_draw_filter_mark(ptr->filter_by_checksum);
    ptr->first_row_index = 0;
    ptr->scroll_box_row = GAMES_WND_SCROLL_FIRST_ROW;
    ptr->selected_row_num = 1;

    if (!ptr->filter_by_checksum)
        games_list_draw_scroll_bar(ptr);

    games_list_draw_list(ptr);
}

void games_list_move_cursor_home(struct GamesListWindow *ptr)
{
    u8 prev_row = ptr->selected_row_num;

    if (ptr->filter_by_checksum)
    {
        if (prev_row <= 1)
            return;
        ptr->selected_row_num = 1;
        games_list_draw_cursor(ptr,prev_row);
        return;
    }

    if (ptr->selected_row_num == 1 && ptr->first_row_index == 0)
        return;

    ptr->selected_row_num = 1;
    ptr->first_row_index = 0;

    games_list_draw_list(ptr); /* full redraw */
    games_list_update_scroll_bar(ptr, ptr->first_row_index);
}

void games_list_move_cursor_end(struct GamesListWindow *ptr)
{
    u8 prev_row = ptr->selected_row_num;

    if (ptr->filter_by_checksum)
    {
        if (prev_row >= ptr->filtered_games_count)
            return;
        ptr->selected_row_num = ptr->filtered_games_count;
        games_list_draw_cursor(ptr,prev_row);
        return;
    }

    u16 max_index = NUM_OF_GAMES - GAMES_WND_LIST_ROWS;
    if (ptr->selected_row_num == GAMES_WND_LIST_ROWS && ptr->first_row_index == max_index)
        return;

    ptr->first_row_index = max_index;
    ptr->selected_row_num = GAMES_WND_LIST_ROWS;
    games_list_draw_list(ptr);
    games_list_update_scroll_bar(ptr, ptr->first_row_index);
}

/* A->toggle filter, C->cancel, B+Up/Down -> page up/down, Left/Right -> Home/End, START - select */
void handle_games_list_window(u8 buttons)
{
    if (IS_DOWN(buttons, BUTTON_MASK_C))
    {
        return_to_main_screen();
        return;
    }

    struct GamesListWindow * ptr = &g_games_list_wnd;
    if (IS_DOWN(buttons, BUTTON_MASK_START))
    {
        u16 toc_index = games_list_get_selected_toc_index(ptr);
        if (toc_index == INVALID_INDEX)
            return;
        display_cheats_select_window(toc_index);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_A))
    {
        games_list_switch_filter_mode(ptr);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_LEFT))
    {
        games_list_move_cursor_home(ptr);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_RIGHT))
    {
        games_list_move_cursor_end(ptr);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_UP))
    {
        games_list_move_cursor_up(ptr,IS_DOWN(buttons, BUTTON_MASK_B) ? GAMES_WND_LIST_ROWS : 1);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_DOWN))
    {
        games_list_move_cursor_down(ptr, IS_DOWN(buttons, BUTTON_MASK_B) ? GAMES_WND_LIST_ROWS : 1);
        return;
    }
}

void display_games_list_window()
{
    if (g_rom_info.header_is_valid && g_rom_info.w_checksum == 0)
    {
        draw_window(NULL, 0, CHKSUM_WND_LEFT, CHKSUM_WND_TOP, CHKSUM_WND_WIDTH, CHKSUM_WND_HEIGHT, COLOR_WHITE_ON_GRAY,
                     (PLANE_A|STYLE_THICK_BORDER|STYLE_ANIMATED|STYLE_SHADOW));
        draw_string("Calculating checksum...", CHKSUM_WND_COL(1), CHKSUM_WND_ROW(1), PLANE_A, COLOR_WHITE_ON_GRAY);

        vdp_disable_vblank_int();
        g_rom_info.w_checksum = calculate_checksum(g_rom_info.rom_start_addr, g_rom_info.rom_end_addr);
        vdp_enable_vblank_int();
        clear_plane(PLANE_A);
    }

    g_ui_mode = MODE_GAMES_LIST;

    draw_window(" Games list ", COLOR_GRAY_ON_WHITE, GAMES_WND_LEFT, GAMES_WND_TOP, GAMES_WND_WIDTH,
                GAMES_WND_HEIGHT, COLOR_WHITE_ON_GRAY, (PLANE_A|STYLE_THICK_BORDER|STYLE_ANIMATED|STYLE_SHADOW));

    /* draw header with filter check box */
    draw_string("[ ] Filter by checksum (", GAMES_WND_COL(1), GAMES_WND_ROW(1), PLANE_A, COLOR_WHITE_ON_GRAY);
    draw_char('A', GAMES_WND_COL(25), GAMES_WND_ROW(1), PLANE_A, COLOR_GOLD_ON_GRAY);
    draw_char(')', GAMES_WND_COL(26), GAMES_WND_ROW(1), PLANE_A, COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_V_BORDER_D_L_CORNER_S, GAMES_WND_LEFT, GAMES_WND_ROW(2), PLANE_A, COLOR_WHITE_ON_GRAY);
    draw_char(CHAR_V_BORDER_D_R_CORNER_S, GAMES_WND_RIGHT, GAMES_WND_ROW(2), PLANE_A, COLOR_WHITE_ON_GRAY);
    for (u8 col = GAMES_WND_COL(1); col <= GAMES_WND_WIDTH; col++)
        draw_char(CHAR_H_BORDER_S, col, GAMES_WND_ROW(2), PLANE_A, COLOR_WHITE_ON_GRAY);

    struct GamesListWindow *ptr = &g_games_list_wnd;
    games_list_unpack_game_titles(ptr);

    if (!ptr->initialized)
    {
        ptr->filter_by_checksum = g_rom_info.header_is_valid;
        if (g_rom_info.header_is_valid)
        {
            u16 first_lut_index = lookup_checksum(g_rom_info.w_checksum);
            ptr->filtered_games_count = get_checksum_matches_count(first_lut_index, g_rom_info.w_checksum);
            ptr->selected_row_num = ptr->filtered_games_count > 0 ? 1 : ROW_NONE;
            if (ptr->filtered_games_count)
            {
                ptr->p_filtered_games_toc_indexes = (u16 *)push_memory(ptr->filtered_games_count * sizeof(u16));
                for (int i = 0; i < ptr->filtered_games_count; i++)
                {
                    u16 toc_index = codes_db_toc_lut[first_lut_index+i].index;
                    ptr->p_filtered_games_toc_indexes[i] = toc_index;
                }
            }
        }
        else
        {
            ptr->selected_row_num = 1;
            ptr->filtered_games_count = 0;
            ptr->p_filtered_games_toc_indexes = NULL;
        }
        ptr->scroll_box_row = GAMES_WND_SCROLL_FIRST_ROW;
        ptr->scroll_bar_row_items = NUM_OF_GAMES / GAMES_WND_SCROLL_RANGE;
        ptr->initialized = true;
    }

    wait_for_vblank();
    games_list_draw_filter_mark(ptr->filter_by_checksum);
    if (!ptr->filter_by_checksum)
        games_list_draw_scroll_bar(ptr);
    games_list_draw_list(ptr);
}

void display_error_message(const char *psz_message)
{
    u16 len = strlen(psz_message);
    u8 wnd_width = len + FONT_WIDTH*2;
    u8 wnd_left = (SCREEN_WIDTH_TILES - wnd_width) / 2;

    play_sound(SID_ERROR);
    draw_window(" Error ", COLOR_WHITE_ON_RED, wnd_left, ERROR_WND_TOP, wnd_width, ERROR_WND_HEIGHT, COLOR_WHITE_ON_RED,
                PLANE_A|STYLE_ANIMATED|STYLE_SHADOW);

    g_ui_mode = MODE_MESSAGE;
    draw_string(psz_message, wnd_left+FONT_WIDTH, ERROR_WND_ROW(1), PLANE_A, COLOR_WHITE_ON_RED);
}

void handle_rom_info_window(u8 buttons)
{
    handle_popup_window(buttons);
}

void display_rom_header_window()
{
    draw_window(" ROM header ", COLOR_GRAY_ON_WHITE, INFO_WND_LEFT, INFO_WND_TOP, INFO_WND_WIDTH, INFO_WND_HEIGHT,
                COLOR_WHITE_ON_GRAY, PLANE_A|STYLE_THICK_BORDER|STYLE_ANIMATED|STYLE_SHADOW);

    if (g_rom_info.hardware_error)
        draw_string("Hardware error !", INFO_WND_COL(9), INFO_WND_ROW(4), PLANE_A, COLOR_WHITE_ON_RED);
    else if (g_rom_info.header_is_valid)
    {
        draw_string("Title:",     INFO_WND_COL(1), INFO_WND_ROW(1), PLANE_A, COLOR_WHITE_ON_GRAY);
        draw_string("Copyright:", INFO_WND_COL(1), INFO_WND_ROW(3), PLANE_A, COLOR_WHITE_ON_GRAY);
        draw_string("Serial:",    INFO_WND_COL(1), INFO_WND_ROW(4), PLANE_A, COLOR_WHITE_ON_GRAY);
        draw_string("Checksum:",  INFO_WND_COL(1), INFO_WND_ROW(5), PLANE_A, COLOR_WHITE_ON_GRAY);
        draw_string("ROM Size:",  INFO_WND_COL(1), INFO_WND_ROW(6), PLANE_A, COLOR_WHITE_ON_GRAY);
        draw_string("Regions:",   INFO_WND_COL(1), INFO_WND_ROW(7), PLANE_A, COLOR_WHITE_ON_GRAY);

        draw_string(g_rom_info.sz_game_title1, INFO_WND_COL(8), INFO_WND_ROW(1), PLANE_A, COLOR_GOLD_ON_GRAY);
        draw_string(g_rom_info.sz_game_title2, INFO_WND_COL(8), INFO_WND_ROW(2), PLANE_A, COLOR_GOLD_ON_GRAY);

        draw_string(g_rom_info.sz_copyright, INFO_WND_COL(12), INFO_WND_ROW(3), PLANE_A, COLOR_GOLD_ON_GRAY);
        draw_string(g_rom_info.sz_serial,    INFO_WND_COL(9),  INFO_WND_ROW(4), PLANE_A, COLOR_GOLD_ON_GRAY);
        draw_string(g_rom_info.sz_checksum,  INFO_WND_COL(11), INFO_WND_ROW(5), PLANE_A, COLOR_GOLD_ON_GRAY);
        draw_string(g_rom_info.sz_rom_size,  INFO_WND_COL(11), INFO_WND_ROW(6), PLANE_A, COLOR_GOLD_ON_GRAY);
        draw_string(g_rom_info.sz_regions,   INFO_WND_COL(11), INFO_WND_ROW(7), PLANE_A, COLOR_GOLD_ON_GRAY);
    }
    else
        draw_string("Invalid header !", INFO_WND_COL(10), INFO_WND_ROW(4), PLANE_A, COLOR_WHITE_ON_RED);

    g_ui_mode = MODE_ROM_INFO;
}

void handle_about_window(u8 buttons)
{
    handle_popup_window(buttons);
}

void display_about_window()
{
    draw_window(NULL, 0, ABOUT_WND_LEFT, ABOUT_WND_TOP, ABOUT_WND_WIDTH, ABOUT_WND_HEIGHT,
                COLOR_WHITE_ON_BLUE, (PLANE_A|STYLE_THICK_BORDER|STYLE_ANIMATED|STYLE_SHADOW));

    int versionLen = strlen(DATABASE_VERSION); /* "Database " + <version> */
    const int maxVersionLen = ABOUT_WND_WIDTH - 4/*2 borders*/ - 9/*"Database "*/;
    char db_version[maxVersionLen + 1];
    if (versionLen <= maxVersionLen)
        strcpy(db_version, DATABASE_VERSION);
    else
    {
        /* "***...~*:0000" */
        strncpy(db_version, DATABASE_VERSION, maxVersionLen - 7);
        db_version[maxVersionLen-7] = '~';
        db_version[maxVersionLen-6] = *(DATABASE_VERSION + versionLen - 6);
        strncpy(db_version + maxVersionLen - 5, DATABASE_VERSION + versionLen - 5, 5);
        db_version[maxVersionLen] = '\0';
        versionLen = maxVersionLen;
    }

    const int pos = (maxVersionLen + 9) / 2 - (versionLen + 9) / 2;

    draw_string("Genie Commander", ABOUT_WND_COL(7),              ABOUT_WND_ROW(1), PLANE_A, COLOR_GREEN_ON_BLUE);
    draw_string("Version ",        ABOUT_WND_COL(9),              ABOUT_WND_ROW(3), PLANE_A, COLOR_WHITE_ON_BLUE);
    draw_string(PROGRAM_VERSION,   ABOUT_WND_COL(9 + 8),          ABOUT_WND_ROW(3), PLANE_A, COLOR_GOLD_ON_BLUE);
    draw_string("Database ",       ABOUT_WND_COL(pos + 2),        ABOUT_WND_ROW(4), PLANE_A, COLOR_WHITE_ON_BLUE);
    draw_string(db_version,        ABOUT_WND_COL(pos + 2 + 9),    ABOUT_WND_ROW(4), PLANE_A, COLOR_GOLD_ON_BLUE);
    draw_string(" cheats for ",    ABOUT_WND_COL(2 + 4),          ABOUT_WND_ROW(5), PLANE_A, COLOR_WHITE_ON_BLUE);
    draw_string(" games",          ABOUT_WND_COL(2 + 4 + 12 + 3), ABOUT_WND_ROW(5), PLANE_A, COLOR_WHITE_ON_BLUE);
    draw_string("github.com/",     ABOUT_WND_COL(3),              ABOUT_WND_ROW(6), PLANE_A, COLOR_WHITE_ON_BLUE);
    draw_string("Stargazer-24",    ABOUT_WND_COL(14),             ABOUT_WND_ROW(6), PLANE_A, COLOR_GOLD_ON_BLUE);
    draw_char('/',  ABOUT_WND_COL(26), ABOUT_WND_ROW(6), PLANE_A, COLOR_WHITE_ON_BLUE);

    char buffer[16];
    word_to_string(NUM_OF_GAMES, buffer);
    draw_string(buffer, ABOUT_WND_COL(2 + 4 + 12), ABOUT_WND_ROW(5), PLANE_A, COLOR_GOLD_ON_BLUE);

    word_to_string(NUM_OF_CHEATS, buffer);
    draw_string(buffer, ABOUT_WND_COL(2), ABOUT_WND_ROW(5), PLANE_A, COLOR_GOLD_ON_BLUE);

    set_sprite_pos(ID_SPRITE_LAMP, 72, 44);
    set_sprite_pos(ID_SPRITE_LAMP_MIRROR, 224, 44);

    g_ui_mode = MODE_ABOUT;
}

void menu_draw_cursor(const struct MenuWindow *ptr, u8 prev_index)
{
    const u8 line_width = MENU_WIDTH;

    if (prev_index != (u8)-1)
        draw_padded_string(MENU_ITEMS[prev_index], line_width, MENU_WND_COL(1), MENU_WND_ROW(prev_index+1), PLANE_A, COLOR_WHITE_ON_GRAY);
    draw_padded_string(MENU_ITEMS[ptr->item_index], line_width, MENU_WND_COL(1), MENU_WND_ROW(ptr->item_index+1), PLANE_A, COLOR_WHITE_ON_BLACK);
}

void menu_move_cursor_up(struct MenuWindow *ptr, u8 n_rows)
{
    u8 prev_index = ptr->item_index;
    if (ptr->item_index == 0)
        ptr->item_index = ARRAY_SIZE(MENU_ITEMS)-1;
    else
    {
        if (n_rows > 1)
            ptr->item_index = 0;
        else
            ptr->item_index--;
    }
    menu_draw_cursor(ptr, prev_index);
}

void menu_move_cursor_down(struct MenuWindow *ptr, u8 n_rows)
{
    u8 prev_index = ptr->item_index;
    if (ptr->item_index == ARRAY_SIZE(MENU_ITEMS)-1)
        ptr->item_index = 0;
    else
    {
        if (n_rows > 1)
            ptr->item_index = ARRAY_SIZE(MENU_ITEMS)-1;
        else
            ptr->item_index++;
    }
    menu_draw_cursor(ptr, prev_index);
}

void menu_activate_item(const struct MenuWindow *ptr)
{
    clear_region(MENU_WND_LEFT, MENU_WND_TOP, MENU_WND_WIDTH+1, MENU_WND_HEIGHT+1, PLANE_A);
    switch (ptr->item_index)
    {
    case MENU_START_GAME:
    {
        u8 fs_valid_codes;
        if (!convert_text_to_bin_codes(&fs_valid_codes))
            return;
        vdp_disable_display();
        stop_sound();
        wait_for_vblank();
        dma_fill_vram(0,0,0);
        vdp_disable_vblank_int();
        upload_codes_and_launch(g_bin_codes, fs_valid_codes, g_main_screen.fix_checksum); //no return
        return;
    }
    case MENU_OPEN_DATABASE:
        display_games_list_window();
        return;
    case MENU_SHOW_HEADER:
        display_rom_header_window();
        return;
    case MENU_ABOUT:
        display_about_window();
        return;
    default:
        return;
    }
}

void handle_menu_window(u8 buttons)
{
    if (IS_DOWN(buttons, BUTTON_MASK_C))
    {
        return_to_main_screen();
        return;
    }

    struct MenuWindow *ptr = &g_menu_wnd;
    if (IS_DOWN(buttons, BUTTON_MASK_A) || IS_DOWN(buttons, BUTTON_MASK_START))
    {
        menu_activate_item(ptr);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_UP))
    {
        menu_move_cursor_up(ptr, IS_DOWN(buttons, BUTTON_MASK_B) ? ARRAY_SIZE(MENU_ITEMS) : 1);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_DOWN))
    {
        menu_move_cursor_down(ptr, IS_DOWN(buttons, BUTTON_MASK_B) ? ARRAY_SIZE(MENU_ITEMS) : 1);
        return;
    }
}

void display_menu_window()
{
    draw_window(" Menu ", COLOR_GRAY_ON_WHITE, MENU_WND_LEFT, MENU_WND_TOP, MENU_WND_WIDTH, MENU_WND_HEIGHT, COLOR_WHITE_ON_GRAY,
                (PLANE_A|STYLE_THICK_BORDER|STYLE_ANIMATED|STYLE_SHADOW));

    for (u8 i = 0; i < ARRAY_SIZE(MENU_ITEMS); i++)
        draw_string(MENU_ITEMS[i], MENU_WND_COL(1), MENU_WND_ROW(i+1), PLANE_A, COLOR_WHITE_ON_GRAY);

    g_menu_wnd.item_index = 0;
    menu_draw_cursor(&g_menu_wnd, -1);

    g_ui_mode = MODE_MENU;
}

void main_window_draw_codes_frame()
{
    draw_window(" Codes ", COLOR_GOLD_ON_BLUE, EDITOR_FRAME_LEFT, EDITOR_FRAME_TOP, EDITOR_FRAME_WIDTH,
                EDITOR_FRAME_HEIGHT, COLOR_WHITE_ON_BLUE, PLANE_B );

    u8 y = EDITOR_TOP;
    for (u8 i = 0; i < NUM_CODES; i++, y += FONT_HEIGHT)
    {
        u8 x = EDITOR_LEFT - 2 * FONT_WIDTH;
        draw_char(code_index_to_char(i), x, y, PLANE_B, COLOR_WHITE_ON_BLUE);
        x += FONT_WIDTH;
        draw_char('.', x, y, PLANE_B, COLOR_WHITE_ON_BLUE);
        x += FONT_WIDTH;
        for (u8 ich = 0; ich < TEXTUAL_CODE_LEN; ich++, x += FONT_WIDTH)
        {
            if (ich == 4)
            {
                draw_char('-', x, y, PLANE_B, COLOR_WHITE_ON_BLUE);
                x += FONT_WIDTH;
            }
            draw_char('.', x, y,PLANE_B, COLOR_BLACK_ON_CYAN);
        }
    }
}

void main_window_display_code(u8 index)
{
    u8 y = EDITOR_TOP + index*FONT_HEIGHT;
    u8 x = EDITOR_LEFT;
    for (u8 i = 0; i < TEXTUAL_CODE_LEN; i++, x += FONT_WIDTH)
    {
        char ch = g_text_codes[index].text[i];
        if (i == 4)
            x += FONT_WIDTH;

        if (ch != INVALID_CHAR)
            draw_char(ch, x, y, PLANE_B, COLOR_BLACK_ON_CYAN);
        else
            draw_char('.', x, y,PLANE_B, COLOR_BLACK_ON_CYAN);
    }
}

void main_window_display_editor_cursor(const struct MainScreen *ptr)
{
    set_sprite_pos(ID_SPRITE_CURSOR, ptr->editor_cursor.x * TILE_WIDTH_PX, (ptr->editor_cursor.y + 1) * TILE_HEIGHT_PX);
}

void main_window_clear_code(struct MainScreen *ptr, u8 index)
{
    play_sound(SID_CLEAR);
    memset(g_text_codes[index].text, INVALID_CHAR, TEXTUAL_CODE_LEN);
    main_window_display_code(index);
    ptr->editor_cursor.x = INIT_EDIT_CURSOR_X;
    main_window_display_editor_cursor(ptr);
}

void main_window_display_codes()
{
    for (u8 i = 0; i < NUM_CODES; i++)
        main_window_display_code(i);
}

void main_window_clear_all_codes(struct MainScreen *ptr)
{
    play_sound(SID_CLEAR);
    clear_codes();
    ptr->editor_cursor.x = INIT_EDIT_CURSOR_X;
    ptr->editor_cursor.y = INIT_EDIT_CURSOR_Y;
    main_window_display_codes();
    main_window_display_editor_cursor(ptr);
}

void main_window_draw_keyboard()
{
    draw_window(" Keyboard ", COLOR_GOLD_ON_BLUE, KEYBOARD_FRAME_LEFT, KEYBOARD_FRAME_TOP, KEYBOARD_FRAME_WIDTH,
                KEYBOARD_FRAME_HEIGHT, COLOR_WHITE_ON_BLUE, PLANE_B );

    for (u8 row = KEYBOARD_TOP; row <= KEYBOARD_BOTTOM; row += FONT_HEIGHT)
    {
        for (u8 col = KEYBOARD_LEFT; col <= KEYBOARD_RIGHT; col += FONT_WIDTH)
        {
            struct CursorPos pos = {.y = row, .x = col};
            u8 map_value = screen_map_value(&pos);
            char ch = field_type(map_value) == FIELD_KEYBOARD ? alphabet_char_by_index(alphabet_char_index(map_value)) : ' ';
            draw_char(ch, col, row, PLANE_B, COLOR_WHITE_ON_BLUE);
        }
    }
}

void main_window_draw_input_cursor(const struct MainScreen *ptr, const struct CursorPos *p_pos, bool highlighted)
{
    u8 value = screen_map_value(p_pos);
    switch (field_type(value))
    {
    case FIELD_CODES:
    {
        struct CodePos pos = text_codes_position(value);
        char ch = g_text_codes[pos.row].text[pos.col];
        if (ch == INVALID_CHAR)
            draw_char('.', p_pos->x, p_pos->y, PLANE_B, (highlighted ? COLOR_WHITE_ON_MAROON : COLOR_BLACK_ON_CYAN));
        else
            draw_char(ch, p_pos->x, p_pos->y, PLANE_B, (highlighted ? COLOR_WHITE_ON_MAROON : COLOR_BLACK_ON_CYAN));
        break;
    }
    case FIELD_KEYBOARD:
    {
        char ch = alphabet_char_by_index(alphabet_char_index(value));
        draw_char(ch, p_pos->x, p_pos->y, PLANE_B, (highlighted ? COLOR_WHITE_ON_MAROON : COLOR_WHITE_ON_BLUE));
        break;
    }
    case FIELD_SETTINGS:
    {
        switch (settings_type(value))
        {
        case SETTINGS_CHECKSUM:
            draw_char(ptr->fix_checksum ? 'X' : ' ', p_pos->x, p_pos->y, PLANE_B, (highlighted ? COLOR_WHITE_ON_MAROON : COLOR_WHITE_ON_BLUE));
            break;
        }
    }
    default:
        break;
    }
}

void main_window_redraw_input_cursor(const struct MainScreen *ptr, const struct CursorPos *p_prev_pos)
{
    if (p_prev_pos)
        main_window_draw_input_cursor(ptr, p_prev_pos, false);

    main_window_draw_input_cursor(ptr, &(ptr->input_cursor), true);
}

void main_window_move_input_cursor(struct MainScreen *ptr, enum CursorDir dir)
{

    struct CursorPos prev_pos = ptr->input_cursor;
    struct CursorPos *p_pos = &ptr->input_cursor;

    bool vertical_dir = false;
    switch (dir)
    {
    case MOVE_UP:
        p_pos->y -= FONT_HEIGHT;
        vertical_dir = true;
        break;
    case MOVE_DOWN:
        p_pos->y += FONT_HEIGHT;
        vertical_dir = true;
        break;
    case MOVE_LEFT:
        p_pos->x -= FONT_WIDTH;
        break;
    case MOVE_RIGHT:
        p_pos->x += FONT_WIDTH;
        break;
    }

    while (true)
    {
        u8 map_value = screen_map_value(p_pos);
        if (vertical_dir && !vertical_move_is_allowed(map_value))
        {
            ptr->input_cursor = prev_pos;
            return;
        }

        if (field_type(map_value) != FIELD_UNDEFINED)
            break;

        char delta = move_delta(map_value);
        if (delta == 0)
        {
            switch (dir)
            {
            case MOVE_RIGHT:
            case MOVE_DOWN:
                delta = 1;
                break;
            case MOVE_LEFT:
            case MOVE_UP:
                delta = -1;
                break;
            }
        }

        if (vertical_dir)
            p_pos->y += delta;
        else
            p_pos->x += delta;

        vertical_dir = !vertical_dir;
    }

    main_window_redraw_input_cursor(ptr, &prev_pos);
}

void main_window_move_editor_cursor(struct MainScreen *ptr, enum CursorDir dir)
{
    struct CursorPos *p_pos = &ptr->editor_cursor;
    switch (dir)
    {
    case MOVE_UP:
        p_pos->y -= FONT_HEIGHT;
        if (p_pos->y >= EDITOR_TOP)
            break;
        p_pos->y = EDITOR_BOTTOM;
        break;
    case MOVE_DOWN:
        p_pos->y += FONT_HEIGHT;
        if (p_pos->y <= EDITOR_BOTTOM)
            break;
        p_pos->y = EDITOR_TOP;
        break;
    case MOVE_LEFT:
        p_pos->x -= FONT_WIDTH;
        if (p_pos->x == EDITOR_SEP_X)
            p_pos->x -= FONT_WIDTH;
        if (p_pos->x >= EDITOR_LEFT)
            break;
        if (p_pos->y == EDITOR_TOP)
            p_pos->x = EDITOR_LEFT;
        else
        {
            p_pos->x = EDITOR_RIGHT;
            p_pos->y -= FONT_HEIGHT;
        }
        break;
    case MOVE_RIGHT:
        p_pos->x += FONT_WIDTH;
        if (p_pos->x == EDITOR_SEP_X)
            p_pos->x += FONT_WIDTH;
        if (p_pos->x <= EDITOR_RIGHT)
            break;

        if (p_pos->y == EDITOR_BOTTOM)
            p_pos->x = EDITOR_RIGHT;
        else
        {
            p_pos->x = EDITOR_LEFT;
            p_pos->y += FONT_HEIGHT;
        }
        break;
    }

    main_window_display_editor_cursor(ptr);
}

void main_window_handle_button_ok(struct MainScreen *ptr)
{
    u8 map_value = screen_map_value(&ptr->input_cursor);

    switch (field_type(map_value))
    {
    case FIELD_CODES:
    {
        ptr->editor_cursor = ptr->input_cursor;
        main_window_display_editor_cursor(ptr);
        break;
    }
    case FIELD_KEYBOARD:
    {
        char ch = alphabet_char_by_index(alphabet_char_index(map_value));

        struct CodePos pos = text_codes_position(screen_map_value(&ptr->editor_cursor));
        g_text_codes[pos.row].text[pos.col] = ch;
        draw_char(ch, ptr->editor_cursor.x, ptr->editor_cursor.y, PLANE_B, COLOR_BLACK_ON_CYAN);
        main_window_move_editor_cursor(ptr, MOVE_RIGHT);
        play_sound(SID_ADD_CHAR);
        break;
    }
    case FIELD_SETTINGS:
    {
        switch (settings_type(map_value))
        {
        case SETTINGS_CHECKSUM:
            ptr->fix_checksum = !ptr->fix_checksum;
            draw_char(ptr->fix_checksum ? 'X' : ' ', ptr->input_cursor.x, ptr->input_cursor.y, PLANE_B, COLOR_WHITE_ON_MAROON);
            break;
        }
    }
    default:
        break;
    }
}

void main_window_handle_button_cancel(struct MainScreen *ptr)
{
    struct CodePos pos = text_codes_position(screen_map_value(&ptr->editor_cursor));
    if (g_text_codes[pos.row].text[pos.col] == INVALID_CHAR)
    {
        /* Move cursor left/up and erase symbol */
        main_window_move_editor_cursor(ptr, MOVE_LEFT);
        pos = text_codes_position(screen_map_value(&ptr->editor_cursor));
    }

    /* Erase symbol under cursor */
    draw_char('.', ptr->editor_cursor.x, ptr->editor_cursor.y, PLANE_B, COLOR_BLACK_ON_CYAN);
    g_text_codes[pos.row].text[pos.col] = INVALID_CHAR;
    main_window_display_editor_cursor(ptr);
    play_sound(SID_ERASE_CHAR);
}

void handle_main_window(u8 buttons)
{
    struct MainScreen *ptr = &g_main_screen;

    if (buttons == BUTTON_NONE)
        return;

    /* Hold A+B+C - reset all codes */
    if (buttons == (u8)~(BUTTON_MASK_B | BUTTON_MASK_C | BUTTON_MASK_A))
    {
        if (++ptr->buttons_hold_counter == 5)
        {
            ptr->buttons_hold_counter = 0;
            main_window_clear_all_codes(ptr);
        }
        return;
    }

    /* Hold B+C clear current code */
    if (buttons == (u8)~(BUTTON_MASK_B | BUTTON_MASK_C))
    {
        if (++ptr->buttons_hold_counter == 4)
        {
            ptr->buttons_hold_counter = 0;
            u8 index = text_codes_position(screen_map_value(&ptr->editor_cursor)).row;
            main_window_clear_code(ptr, index);
        }
        return;
    }

    ptr->buttons_hold_counter = 0;
    if (IS_DOWN(buttons, BUTTON_MASK_B))
    {
        /* Move codes editor's cursor */
        if (IS_DOWN(buttons, BUTTON_MASK_UP | BUTTON_MASK_DOWN | BUTTON_MASK_LEFT | BUTTON_MASK_RIGHT))
        {
            play_sound(SID_CURSOR_MOVE);
            if (IS_DOWN(buttons, BUTTON_MASK_RIGHT))
                main_window_move_editor_cursor(ptr, MOVE_RIGHT);

            if (IS_DOWN(buttons, BUTTON_MASK_LEFT))
                main_window_move_editor_cursor(ptr, MOVE_LEFT);

            if (IS_DOWN(buttons, BUTTON_MASK_UP))
                main_window_move_editor_cursor(ptr, MOVE_UP);

            if (IS_DOWN(buttons, BUTTON_MASK_DOWN))
                main_window_move_editor_cursor(ptr, MOVE_DOWN);
        }
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_START))
    {
        hide_sprite(ID_SPRITE_CURSOR);
        display_menu_window();
        return;
    }

    /* Button A: Enter/Confirm */
    if (IS_DOWN(buttons, BUTTON_MASK_A))
    {
        main_window_handle_button_ok(ptr);
        return;
    }

    /* Button C: Clear/Cancel */
    if (IS_DOWN(buttons, BUTTON_MASK_C))
    {
        main_window_handle_button_cancel(ptr);
        return;
    }

    if (IS_DOWN(buttons, BUTTON_MASK_RIGHT))
        main_window_move_input_cursor(ptr, MOVE_RIGHT);

    if (IS_DOWN(buttons, BUTTON_MASK_LEFT))
        main_window_move_input_cursor(ptr, MOVE_LEFT);

    if (IS_DOWN(buttons, BUTTON_MASK_UP))
        main_window_move_input_cursor(ptr, MOVE_UP);

    if (IS_DOWN(buttons, BUTTON_MASK_DOWN))
        main_window_move_input_cursor(ptr, MOVE_DOWN);
}

void display_main_window()
{
    draw_window(NULL, 0, 0, 0, SCREEN_WIDTH_TILES, SCREEN_HEIGHT_TILES, COLOR_WHITE_ON_BLUE, PLANE_B|STYLE_THICK_BORDER);

    draw_string("[ ] Fix checksum", 20, 14, PLANE_B, COLOR_WHITE_ON_BLUE);

    draw_string(" -Enter;  -Erase;      -Open menu", 2, 20, PLANE_B, COLOR_WHITE_ON_BLUE);
    draw_char('A', 2, 20, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char('C', 11, 20, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_string("START", 20, 20, PLANE_B, COLOR_GOLD_ON_BLUE);

    draw_string("Hold  +  to clear,  + +  to clear all", 2, 22, PLANE_B, COLOR_WHITE_ON_BLUE);
    draw_char('B', 7, 22, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char('C', 9, 22, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char('A', 21, 22, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char('B', 23, 22, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char('C', 25, 22, PLANE_B, COLOR_GOLD_ON_BLUE);

    draw_string("Hold  +     to move editor cursor", 2, 24, PLANE_B, COLOR_WHITE_ON_BLUE);
    draw_char('B', 7, 24, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char(CHAR_UP_ARROW, 9, 24, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char(CHAR_DOWN_ARROW, 10, 24, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char(26, 11, 24, PLANE_B, COLOR_GOLD_ON_BLUE);
    draw_char(27, 12, 24, PLANE_B, COLOR_GOLD_ON_BLUE);

    main_window_draw_keyboard();
    main_window_draw_codes_frame();

    struct MainScreen *ptr = &g_main_screen;

    ptr->input_cursor.x = INIT_INPUT_CURSOR_X;
    ptr->input_cursor.y = INIT_INPUT_CURSOR_Y;
    ptr->editor_cursor.x = INIT_EDIT_CURSOR_X;
    ptr->editor_cursor.y = INIT_EDIT_CURSOR_Y;

    draw_char((ptr->fix_checksum ? 'X' : ' '), 21, 14, PLANE_B, COLOR_WHITE_ON_BLUE);

    main_window_display_codes();
    main_window_redraw_input_cursor(ptr, NULL);
    main_window_display_editor_cursor(ptr);
}

void init_region_info(const char *ps_header_regions)
{
    if ( !is_valid_region_char(ps_header_regions[1]) &&
            !is_valid_region_char(ps_header_regions[2]) )
    {
        char ch = ps_header_regions[0];
        if (is_valid_region_char(ch))
        {
            g_rom_info.sz_regions[0] = ch;
            g_rom_info.sz_regions[1] = 0;
        }
        else
        {
            const char *psz_regions = regions_from_char(ch);
            strcpy(g_rom_info.sz_regions, psz_regions);
        }
    }
    else
    {
        char *psz = g_rom_info.sz_regions;
        for (int i = 0; i < 3; i++)
        {
            char ch = *ps_header_regions++;
            if (is_valid_region_char(ch))
                *psz++ = ch;
        }
        *psz = 0;
    }
}

void init_game_title(const char *ps_header_title)
{
    strncpy(g_rom_info.sz_game_title1, ps_header_title, sizeof(g_rom_info.sz_game_title1)-1);
    strncpy(g_rom_info.sz_game_title2, ps_header_title + sizeof(g_rom_info.sz_game_title1)-1, sizeof(g_rom_info.sz_game_title2)-1);
}

void init_vars()
{
    g_randbase = 0xc427;
    clear_codes();

    memset(&g_games_list_wnd, 0, sizeof(g_games_list_wnd));
    memset(&g_cheats_select_wnd, 0, sizeof(g_cheats_select_wnd));
    memset(&g_menu_wnd, 0, sizeof(g_menu_wnd));
    memset(&g_main_screen, 0, sizeof(g_main_screen));
    memset(&g_screen_saver, 0, sizeof(g_screen_saver));

    __attribute__((aligned(2))) struct RomHeader header;

    memset(&header, 0, sizeof(header));
    read_rom_header(&header);

    memset(&g_rom_info, 0, sizeof(g_rom_info));

    if (memcmp(&rom_header, &header, sizeof(header)) == 0)
    {
        g_rom_info.hardware_error = true; /* Failed to map target. ROM is running in emulator, or hardware error. */
        return;
    }

    const char *sign = header.s_hardware;
    g_rom_info.header_is_valid = (sign[0] == 'S' && sign[1] == 'E' && sign[2] == 'G' && sign[3] == 'A');
    if (!g_rom_info.header_is_valid)
        return;

    g_rom_info.w_checksum = header.w_checksum;
    g_rom_info.rom_start_addr = header.dw_rom_start_addr;
    g_rom_info.rom_end_addr = header.dw_rom_end_addr;
    hex_word_to_string(header.w_checksum, g_rom_info.sz_checksum);

    strncpy(g_rom_info.sz_serial, header.s_serial, sizeof(g_rom_info.sz_serial)-1);
    strncpy(g_rom_info.sz_copyright, header.s_company_date, sizeof(g_rom_info.sz_copyright)-1);

    if (is_game_title_empty(header.s_overseas_title, sizeof(header.s_overseas_title)))
        init_game_title(header.s_domestic_title);
    else
        init_game_title(header.s_overseas_title);

    init_region_info(header.s_regions);
    size_to_string(header.dw_rom_end_addr-header.dw_rom_start_addr+1, g_rom_info.sz_rom_size);
}

void screen_saver_create_star(struct ScreenSaverStar *p_star, s32 counter, u16 min_time, u16 max_time)
{
    u16 rnd = random();
    p_star->x = (rnd >> 8) % SCREEN_WIDTH_TILES;
    p_star->y = (rnd & 0xff) % (SCREEN_HEIGHT_TILES-1);
    p_star->next_stage = 1;
    u16 time = random() % max_time;
    p_star->next_event_counter = counter + min_time + time;
    p_star->massive = time < (max_time / 20);
}

void handle_screen_saver(u8 buttons)
{
    if (buttons != BUTTON_NONE)
    {
        for (int i = 0; i < STAR_SPRITES_COUNT; i++)
            hide_sprite(ID_SPRITE_FIRST_STAR+i);

        g_screen_saver_time = get_vblank_counter() + SCREEN_SAVER_TIMEOUT;
        set_vertical_scroll(0);
        g_ui_mode = g_screen_saver.prev_ui_mode;
        return;
    }

    s32 counter = get_vblank_counter();
    u8 *p_update_indexes = g_screen_saver.p_update_list;
    for (u8 i = 0; i < STAR_SPRITES_COUNT; i++)
    {
        struct ScreenSaverStar *p_star = g_screen_saver.p_stars + i;
        if (p_star->next_event_counter - counter >= 0)
            continue;
        *p_update_indexes++ = i;
        g_screen_saver.update_list_size++;
        if (p_star->next_stage == 0 || p_star->next_stage == 5 || (p_star->next_stage == 2 && !p_star->massive))
        {
            screen_saver_create_star(p_star, counter, 60, 600);
            continue;
        }
        switch (p_star->next_stage)
        {
        case 1:
            p_star->next_stage = 2;
            p_star->next_event_counter = counter + 7;
            break;
        case 2:
            p_star->next_stage = 3;
            p_star->next_event_counter = counter + 7;
            break;
        case 3:
            p_star->next_stage = 4;
            p_star->next_event_counter = counter + 7;
            break;
        case 4:
            p_star->next_stage = 5;
            p_star->next_event_counter = counter + 7;
            break;
        }
    }
}

void start_screen_saver()
{
    void *ptr = get_free_buffer();
    g_screen_saver.p_stars = (struct ScreenSaverStar *)ptr;
    ptr = align_pointer((u8*)ptr + sizeof(struct ScreenSaverStar)*STAR_SPRITES_COUNT);
    g_screen_saver.p_update_list = (u8*)ptr;
    g_screen_saver.update_list_size = 0;

    u32 counter = get_vblank_counter();
    set_random_seed(g_rom_info.w_checksum ^ (counter & 0xffff) ^ (counter >> 16));
    for (int i = 0; i < STAR_SPRITES_COUNT; i++)
    {
        struct ScreenSaverStar *p_star = g_screen_saver.p_stars + i;
        screen_saver_create_star(p_star, counter, 1, 300);
    }

    set_vertical_scroll(224);
    if (g_ui_mode == MODE_MAIN_SCREEN)
        hide_sprite(ID_SPRITE_CURSOR);
    g_screen_saver.prev_ui_mode = g_ui_mode;
    g_ui_mode = MODE_SCREENSAVER;
}

void handle_timer(u32 counter)
{
    if (g_ui_mode == MODE_MAIN_SCREEN)
    {
        struct MainScreen *ptr = &g_main_screen;
        u8 counter = ++(ptr->cursor_animation_counter);
        if (counter > 15)
        {
            ptr->cursor_animation_counter = 0;
            main_window_display_editor_cursor(ptr);
        }
        else if (counter > 7)
            hide_sprite(ID_SPRITE_CURSOR);
    }
    else if (g_ui_mode == MODE_SCREENSAVER)
    {
        const u8 *p_indexes = g_screen_saver.p_update_list;
        for (int i = 0; i < g_screen_saver.update_list_size; i++)
        {
            struct ScreenSaverStar *p_star = g_screen_saver.p_stars + p_indexes[i];
            enum SpriteId sprite_id = ID_SPRITE_FIRST_STAR + p_indexes[i];
            switch (p_star->next_stage)
            {
            case 0:
                hide_sprite(sprite_id);
                break;
            case 1:
                set_sprite_pal(sprite_id, PAL0);
                set_sprite_tile(sprite_id, SPRITE_TILE_STAR1);
                set_sprite_pos(sprite_id, p_star->x * TILE_WIDTH_PX, p_star->y * TILE_HEIGHT_PX);
                break;
            case 2:
                set_sprite_pal(sprite_id, PAL1);
                set_sprite_tile(sprite_id, SPRITE_TILE_STAR2);
                break;
            case 3:
                set_sprite_tile(sprite_id, SPRITE_TILE_STAR3);
                break;
            case 4:
                set_sprite_tile(sprite_id, SPRITE_TILE_STAR4);
                break;
            case 5:
                set_sprite_tile(sprite_id, SPRITE_TILE_STAR5);
                break;
            }
        }
        g_screen_saver.update_list_size = 0;
        return;
    }

    if (g_screen_saver_time - (s32)counter < 0)
    {
        start_screen_saver();
        return;
    }
}

u8 read_buttons()
{
    u8 buttons = read_joypads();
    if (g_ui_mode == MODE_SCREENSAVER)
        return buttons;
    if (buttons != BUTTON_NONE)
        g_screen_saver_time = get_vblank_counter() + SCREEN_SAVER_TIMEOUT;
    return buttons;
}

u8 wait_for_any_button()
{
    u8 buttons;
    do
    {
        wait_for_vblank();
        handle_timer(get_vblank_counter());
        buttons = read_buttons();
    }
    while (buttons == BUTTON_NONE && g_ui_mode != MODE_SCREENSAVER);
    return buttons;
}

void run()
{
    g_screen_saver_time = get_vblank_counter() + SCREEN_SAVER_TIMEOUT;
    g_ui_mode = MODE_MAIN_SCREEN;
    display_main_window();

    u8 buttons = BUTTON_NONE;
    /* main loop */
    while (true)
    {
        if (g_ui_mode == MODE_SCREENSAVER)
            buttons = read_buttons();
        else
            buttons = wait_for_any_button();

        /* handle button hold */
        u8 frames_delay = 30; /* initial delay */
        u8 prev_buttons = buttons;
        do
        {
            switch (g_ui_mode)
            {
            case MODE_MAIN_SCREEN:
                handle_main_window(buttons);
                break;
            case MODE_MENU:
                handle_menu_window(buttons);
                break;
            case MODE_ABOUT:
                handle_about_window(buttons);
                break;
            case MODE_MESSAGE:
                handle_popup_window(buttons);
                break;
            case MODE_ROM_INFO:
                handle_rom_info_window(buttons);
                break;
            case MODE_GAMES_LIST:
                handle_games_list_window(buttons);
                break;
            case MODE_CHEATS_SELECT:
                handle_cheats_select_window(buttons);
                break;
            case MODE_SCREENSAVER:
                handle_screen_saver(buttons);
                break;
            }

            for (int i = 0; i < frames_delay; i++)
            {
                wait_for_vblank();
                handle_timer(get_vblank_counter());
                buttons = read_buttons();
                if (buttons != prev_buttons)
                    break;
            }
            frames_delay = 10; /* subsequent delays */
        }
        while (buttons == prev_buttons);
    }
}

void main()
{
    bool cold_start = false;

    if (!((*(vu8 *)ADDR_JOY1_CONTROL_B) & 0x40))
    {
        /* The port check might produce false positive on TCT-based clones.
         * Writing to TMSS register is harmless, but requires own check for cold start */
        cold_start = true;
        if (((*(vu8 *)ADDR_VERSION_REG_B) & 0x0F) != 0)
            *(vu32 *)ADDR_TMSS_REG = ROM_SIGNATURE;

        reset_psg();
        vdp_reset_hcounter();
        *(vu8 *)ADDR_JOY1_CONTROL_B = 0x40;
    }

    load_null_sound_driver();

    DI();

    init_memory();
    init_vars();
    init_input();
    init_vdp();

    cold_start = is_cold_start();

    load_sound_driver(psg_sound, sizeof(psg_sound));

    vdp_enable_display();
    EI();
    vdp_enable_vblank_int();

    if (cold_start)
    {
        display_about_window();
        for (int i = 0; i < 41; i++)
        {
            wait_for_vblank();
            if (read_joypads() != BUTTON_NONE)
                break;
        }
        clear_plane(PLANE_A);
        hide_sprite(ID_SPRITE_LAMP);
        hide_sprite(ID_SPRITE_LAMP_MIRROR);
    }
    else
    {
        wait_for_vblank();
        clear_plane(PLANE_A);
        u8 fs_valid_codes = download_codes(g_bin_codes);
        convert_bin_to_text_codes(fs_valid_codes);
        g_main_screen.fix_checksum = (fs_valid_codes & VALID_BITS_CHECKSUM) ? true : false;
    }

    run();
}


