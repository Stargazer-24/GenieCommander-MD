# ifndef _DISPLAY_H_
# define _DISPLAY_H_

# include <types.h>
# include <vdp.h>

# define SCREEN_WIDTH_PX    320
# define SCREEN_HEIGHT_PX   224

# define TILE_WIDTH_PX      8
# define TILE_HEIGHT_PX     8

# define SCREEN_WIDTH_TILES     (SCREEN_WIDTH_PX/TILE_WIDTH_PX)     /* 40 */
# define SCREEN_HEIGHT_TILES    (SCREEN_HEIGHT_PX/TILE_HEIGHT_PX)   /* 28 */

# define FONT_HEIGHT    2
# define FONT_WIDTH     1

/* special characters */
# define CHAR_EMPTY                 0
# define CHAR_STAR1                 1
# define CHAR_STAR2                 2
# define CHAR_STAR3                 3
# define CHAR_STAR4                 4
# define CHAR_STAR5                 5
# define CHAR_UP_ARROW              6
# define CHAR_DOWN_ARROW            7
# define CHAR_CHECKER_PATTERN       8
# define CHAR_H_BORDER_S            9
# define CHAR_H_BORDER_D            10
# define CHAR_V_BORDER_S            11
# define CHAR_V_BORDER_D            12
# define CHAR_TL_CORNER_S           13
# define CHAR_TL_CORNER_D           14
# define CHAR_TR_CORNER_S           15
# define CHAR_TR_CORNER_D           16
# define CHAR_BL_CORNER_S           17
# define CHAR_BL_CORNER_D           18
# define CHAR_BR_CORNER_S           19
# define CHAR_BR_CORNER_D           20
# define CHAR_V_BORDER_D_R_CORNER_S 21
# define CHAR_V_BORDER_D_L_CORNER_S 22
# define CHAR_H_BORDER_S_T_CORNER_S 23
# define CHAR_RIGHT_ARROW           24
# define CHAR_H_BORDER_S_B_CORNER_S 25

# define CHAR_CHECK_MARK    'X'

# define MAKE_COLOR_ID(palette,pattern_group)   ((palette) << 4 | ((pattern_group) & 0x0F))
# define PALETTE_FROM_COLOR_ID(color_id)        (((color_id) >> 4) & 0x0F)
# define PATTERN_GROUP_FROM_COLOR_ID(color_id)  ((color_id) & 0x0F)

# define COLOR_WHITE_ON_BLUE        MAKE_COLOR_ID(0,0)
# define COLOR_GREEN_ON_BLUE        MAKE_COLOR_ID(1,0)
# define COLOR_GOLD_ON_BLUE         MAKE_COLOR_ID(2,0)
# define COLOR_BLACK_ON_CYAN        MAKE_COLOR_ID(3,0)
# define COLOR_WHITE_ON_GRAY        MAKE_COLOR_ID(0,1)
# define COLOR_WHITE_ON_BLACK       MAKE_COLOR_ID(1,1)
# define COLOR_GOLD_ON_GRAY         MAKE_COLOR_ID(2,1)
# define COLOR_BLACK_ON_GRAY        MAKE_COLOR_ID(3,1)
# define COLOR_GRAY_ON_WHITE        MAKE_COLOR_ID(0,2)
# define COLOR_WHITE_ON_RED         MAKE_COLOR_ID(1,2)
# define COLOR_WHITE_ON_MAROON      MAKE_COLOR_ID(2,2)
# define COLOR_DARK_GRAY_ON_GRAY    MAKE_COLOR_ID(3,2)

# define STYLE_PLANE_MASK   0x01
# define STYLE_ANIMATED     0x02
# define STYLE_THICK_BORDER 0x04
# define STYLE_SHADOW       0x08

enum SpriteId
{
    ID_SPRITE_CURSOR = 0,
    ID_SPRITE_LAMP,
    ID_SPRITE_LAMP_MIRROR,
    ID_SPRITE_FIRST_STAR
};

# define STAR_SPRITES_COUNT 20 /* max.number of stars on screen */

/* screen saver star's evolution stages */
# define SPRITE_TILE_STAR1  5
# define SPRITE_TILE_STAR2  7
# define SPRITE_TILE_STAR3  9
# define SPRITE_TILE_STAR4  11
# define SPRITE_TILE_STAR5  13

void init_vdp();
void wait_for_vblank();
u32 get_vblank_counter();
void vdp_reset_hcounter();

void vdp_disable_display();
void vdp_enable_display();
void vdp_disable_vblank_int();
void vdp_enable_vblank_int();

enum PlaneId
{
    PLANE_A = 0,
    PLANE_B = 1
};

void dma_fill_vram(u16 vram_offset, u8 fill_value, u16 size);
void dma_transfer_to_vram(u32 src_addr_word, u16 num_words, u16 vram_offset);
void copy_to_vram(const void * src_addr, u16 num_bytes, u16 vram_offset);
void clear_plane(enum PlaneId plane);
void clear_region(u8 left, u8 top, u8 width, u8 height, enum PlaneId plane);
void set_vertical_scroll(u16 lines);

void draw_char(char ch, u8 x, u8 y, enum PlaneId plane, u8 color_id);
void draw_string(const char* psz_string, u16 x, u16 y, enum PlaneId plane, u8 color_id);
void draw_padded_string(const char *psz_string, u8 length, u16 x, u16 y, enum PlaneId plane, u8 color_id);
void draw_border(u8 left, u8 top, u8 right, u8 bottom, u8 color_id, u8 fs_style);
void draw_window(const char* title, u8 title_color, u8 x, u8 y, u8 width, u8 height, u8 border_color, u8 fs_style);

void set_sprite_pos(enum SpriteId id, u16 x_px, u16 y_px);
void set_sprite_pal(enum SpriteId id, u8 palette_id);
void set_sprite_tile(enum SpriteId id, u16 tile_num);
void hide_sprite(enum SpriteId id);


# endif /* _DISPLAY_H_ */
