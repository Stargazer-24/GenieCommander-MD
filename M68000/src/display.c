# include "display.h"
# include "common.h"
# include "font.h"
# include "mem.h"

# include <memory.h>
# include <vdp_spr.h>
# include <vdp_tile.h>
# include <string.h>


# define VDP_REG_MODE_2         0x01
# define VDP_REG_H_COUNTER      0x0A
# define VDP_REG_AUTO_INC       0x0F /* After changing this register, VDP address must be also reset. Otherwise things will not work! */
# define VDP_REG_DMA_LEN_LO     0x13
# define VDP_REG_DMA_LEN_HI     0x14
# define VDP_REG_DMA_SRC_LO     0x15
# define VDP_REG_DMA_SRC_MID    0x16
# define VDP_REG_DMA_SRC_HI     0x17

# define DMA_SRC_CPU    0x00
# define DMA_SRC_FILL   0x80
# define DMA_SRC_VRAM   0xC0

# define CMDW_SET_REG(reg,value)        ((0x8000 + ((u16)(reg) << 8)) | (u16)((value) & 0xFF))
# define CMDL_SET_CRAM_ADDR_WR(addr)    VDP_WRITE_CRAM_ADDR(addr)
# define CMDL_SET_VRAM_ADDR_WR(addr)    VDP_WRITE_VRAM_ADDR(addr)
# define CMDL_SET_VRAM_ADDR_RD(addr)    VDP_READ_VRAM_ADDR(addr)
# define CMDL_SET_VSRAM_ADDR_WR(addr)   VDP_WRITE_VSRAM_ADDR(addr)

# define PLANE_WIDTH_TILES          64
# define TILE_ATTR_SIZE             2
# define PALETTE_SIZE               32
# define NUM_PALETTES               4
# define TILE_PATTERN_SIZE          32
# define SPRITE_TABLE_ENTRY_SIZE    8
# define PACKED_FONT_CHAR_SIZE      16
# define NUM_VDP_CONTROL_REGISTERS  19
# define FONT_TABLE_SIZE            128
# define PLANE_NAMETABLE_ROW_SIZE   (PLANE_WIDTH_TILES * TILE_ATTR_SIZE)

# define PLANE_B_NAMETABLE_VRAM_OFFSET 0xE000
# define PLANE_A_NAMETABLE_VRAM_OFFSET 0xC000

# define NAMETABLE_OFFSET(plane)    ((plane) == PLANE_A ? (PLANE_A_NAMETABLE_VRAM_OFFSET) : (PLANE_B_NAMETABLE_VRAM_OFFSET))

# define VDP_STATUS_DMA     0x02
# define VDP_CMD_DMA_FLAG   0x80

# define SPRITE_TBL_VRAM_OFFSET     0xA800
# define SPRITE_TILES_VRAM_OFFSET   0xA000
# define VRAM_FONT_TILES_OFFSET     TILE_PATTERN_SIZE
# define VRAM_TILES_OFFSET          (VRAM_FONT_TILES_OFFSET + (256 * TILE_PATTERN_SIZE))

# define FONT_TILE_ATTR(ch,priority,color_id) TILE_ATTR_FULL(PALETTE_FROM_COLOR_ID(color_id),(priority) & 1,/*flipV*/0,/*flipH*/0, \
    VRAM_FONT_TILES_OFFSET/TILE_PATTERN_SIZE + (PATTERN_GROUP_FROM_COLOR_ID(color_id)*FONT_TABLE_SIZE + (ch)) * 2)

# define CLEAR_TILE_ATTR(priority) TILE_ATTR_FULL(/*palette*/0,(priority),/*flipV*/0,/*flipH*/0, \
    VRAM_FONT_TILES_OFFSET/TILE_PATTERN_SIZE + (PATTERN_GROUP_FROM_COLOR_ID(3)*FONT_TABLE_SIZE + FONT_TABLE_SIZE) * 2)

# define PLANE_PRIORITY(plane)      ((plane) == PLANE_A ? 1 : 0)

void aplib_unpack(const u8 *src, u8* dest);

vu32 dw_vblank_counter; /* incremented externally on Vblank interrupt */

u16 vdp_control_registers_cache[NUM_VDP_CONTROL_REGISTERS];
static const u16 vdp_control_registers[NUM_VDP_CONTROL_REGISTERS] =
{
    0x8004, /* Mode register 1: Normal operation, display enabled */
    0x8114, /* Mode register 2: 224px(NTSC) mode,DMA enabled,Fill display with bckg col,VBlank int disabled */
    0x8230, /* Plane A nametable offset: 0xC000 */
    0x832C, /* Window nametable offset: 0xB000 */
    0x8407, /* Plane B nametable offset: 0xE000 */
    0x8554, /* Sprite table offset: 0xA800 */
    0x8600, /* Unused (for 128kB VRAM) */
    0x8700, /* Background color: palette=0, index=0 */
    0x8800, /* Unused (for MasterSystem mode) */
    0x8900, /* Unused (for MasterSystem mode) */
    0x8AFF, /* Scanline interrupt counter: 255 */
    0x8B00, /* Mode register 3: H-scroll mode=fullscreen, V-scroll mode=fullscreen */
    0x8C89, /* Mode register 4: 320px (40 cell) wide mode, no interlace, shadow/highlight enabled */
    0x8D2B, /* H-scroll table offset: 0xAC00 */
    0x8E00, /* Unused (for 128kB VRAM) */
    0x8F02, /* Auto-increment value: 2 */
    0x9011, /* Plane size: 512x512 px (64x64 cells) */
    0x9100, /* Window X: 0 */
    0x9200  /* Window Y: 0 */
};

/* Format of palette entries is BGR 4:4:4, and only even numbers are used
 * First color of each palette is 'transparent'
 * Last 2 colors of last palette will mess up shadow/highlight if used for sprites! */
static const u16 palettes[NUM_PALETTES*PALETTE_SIZE/2] = {
    0x000, 0xEEE, 0xA00, 0xEEE, 0xAAA, 0xAAA, 0xEEE, 0x880, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000,
    0x000, 0x0E0, 0xA00, 0xEEE, 0x000, 0xEEE, 0x00E, 0xEEE, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000,
    0x000, 0x0EE, 0xA00, 0x0EE, 0xAAA, 0xEEE, 0x00A, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000,
    0x000, 0x000, 0x880, 0x000, 0xAAA, 0x666, 0xAAA, 0x015, 0x016, 0x027, 0x049, 0x06B, 0x08D, 0x0BF, 0x000, 0x000
};

static const u8 lamp_tiles_pattern[] =
{
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
    0x7A, 0xBC, 0x90, 0x00,
    0xAB, 0x99, 0xC0, 0x00,

    0xAB, 0x00, 0xBB, 0xBC,
    0xAB, 0x0A, 0xAA, 0xBB,
    0x9A, 0x99, 0xAA, 0xAA,
    0x7A, 0xB0, 0x8A, 0xAA,
    0x00, 0x00, 0x07, 0x99,
    0x00, 0x00, 0x00, 0x0A,
    0x00, 0x00, 0x79, 0xAA,
    0x00, 0x79, 0x99, 0xAA,

    0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x70,
    0x00, 0x00, 0x07, 0xA7,
    0x00, 0x00, 0x08, 0xC8,
    0x00, 0x00, 0x0C, 0xDC,
    0x00, 0x00, 0x0C, 0xDC,
    0x00, 0x00, 0x0C, 0xDC,
    0x00, 0x00, 0x00, 0xC0,

    0xCD, 0x90, 0x00, 0x98,
    0xBB, 0xDC, 0xBA, 0xA7,
    0xAA, 0xAA, 0xA9, 0x00,
    0xAA, 0xA9, 0x70, 0x00,
    0x99, 0x70, 0x00, 0x00,
    0xA0, 0x00, 0x00, 0x00,
    0xBA, 0xA9, 0x70, 0x00,
    0xAB, 0xAA, 0x97, 0x00,
 };

static const u8 cursor_tile_pattern[] =
{
	0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00,
	0x11, 0x11, 0x11, 0x11,
	0x11, 0x11, 0x11, 0x11,
};

/* initially all sprites are positioned off-screen (top-left corner of visible window:128x128) */
static const VDPSprite sprite_table[] = {
    {
        /* id=0 "cursor" */
        .y = 0x20, /* y=32 */
        .size = SPRITE_SIZE(1,1),
        .link = 1,
        .attribut = TILE_ATTR_FULL(PAL0,/*priority*/1,/*flipV*/0,/*flipH*/0,SPRITE_TILES_VRAM_OFFSET/TILE_PATTERN_SIZE),
        .x = 0x20, /* x=32 */
    },
    {
        /* id=1 "lamp 1" */
        .y = 0x20, /* y=32 */
        .size = SPRITE_SIZE(2,2),
        .link = 2,
        .attribut = TILE_ATTR_FULL(PAL3,/*priority*/1,/*flipV*/0,/*flipH*/0,SPRITE_TILES_VRAM_OFFSET/TILE_PATTERN_SIZE+1),
        .x = 0x20 /* x=32 */
    },
    {
        /* id=2 "lamp 2" */
        .y = 0x20, /* y=32 */
        .size = SPRITE_SIZE(2,2),
        .link = ID_SPRITE_FIRST_STAR,
        .attribut = TILE_ATTR_FULL(PAL3,/*priority*/1,/*flipV*/0,/*flipH*/1,SPRITE_TILES_VRAM_OFFSET/TILE_PATTERN_SIZE+1),
        .x = 0x20 /* x=32 */
    }
};


void wait_for_vblank()
{
    u32 dw_counter = dw_vblank_counter;
    while (dw_counter == dw_vblank_counter)
        ;/* wait */
}

u32 get_vblank_counter()
{
    return dw_vblank_counter;
}

void vdp_reset_hcounter()
{
    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_H_COUNTER,0);
}

void vdp_disable_display()
{
    vdp_control_registers_cache[1] &= ~(1 << 6);
    *(vu16 *)VDP_CTRL_PORT = vdp_control_registers_cache[1];
}

void vdp_enable_display()
{
    vdp_control_registers_cache[1] |= (1 << 6);
    *(vu16 *)VDP_CTRL_PORT = vdp_control_registers_cache[1];
}

void vdp_disable_vblank_int()
{
    vdp_control_registers_cache[1] &= ~(1 << 5);
    *(vu16 *)VDP_CTRL_PORT = vdp_control_registers_cache[1];
}

void vdp_enable_vblank_int()
{
    vdp_control_registers_cache[1] |= (1 << 5);
    *(vu16 *)VDP_CTRL_PORT = vdp_control_registers_cache[1];
}

/* Passing size = 0, will fill entire VRAM. */
void dma_fill_vram(u16 vram_offset, u8 fill_value, u16 size)
{
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;
    vu16 *pwc = (vu16 *)VDP_CTRL_PORT;
    vu8 *pbyd = (vu8 *)VDP_DATA_PORT;

    /* Size isn't divided by 2 for DMA fill. */
    *pwc = CMDW_SET_REG(VDP_REG_AUTO_INC,1);
    *pwc = CMDW_SET_REG(VDP_REG_DMA_LEN_LO,size-1);
    *pwc = CMDW_SET_REG(VDP_REG_DMA_LEN_HI,(size-1) >> 8);
    *pwc = CMDW_SET_REG(VDP_REG_DMA_SRC_HI,DMA_SRC_FILL);
    *plc = CMDL_SET_VRAM_ADDR_WR(vram_offset) | VDP_CMD_DMA_FLAG;
    *pbyd = fill_value; /* value is single byte */

    while ( (*(vu16 *)VDP_CTRL_PORT) & VDP_STATUS_DMA); /* wait for DMA to finish */
}

void dma_transfer_to_vram(u32 src_addr_word, u16 num_words, u16 vram_offset)
{
    vu16 *pw = (vu16 *)VDP_CTRL_PORT;
    vu32 *pl = (vu32 *)VDP_CTRL_PORT;

    *pw = CMDW_SET_REG(VDP_REG_DMA_LEN_LO, num_words);
    *pw = CMDW_SET_REG(VDP_REG_DMA_LEN_HI,(num_words >> 8));
    *pw = CMDW_SET_REG(VDP_REG_DMA_SRC_LO, src_addr_word);
    *pw = CMDW_SET_REG(VDP_REG_DMA_SRC_MID,(src_addr_word >> 8));
    *pw = CMDW_SET_REG(VDP_REG_DMA_SRC_HI, (src_addr_word >> 16));
    *pl = CMDL_SET_VRAM_ADDR_WR(vram_offset) | VDP_CMD_DMA_FLAG;
}

void copy_to_vram(const void * src_addr, u16 num_bytes, u16 vram_offset)
{
    /* 1. source must be within 128k page */
    /* 2. source address and size must be divided by 2 */
    u32 src_addr_word;
    memcpy(&src_addr_word, &src_addr, 4);
    src_addr_word /= 2;
    u16 num_words = num_bytes / 2;
    u32 tmp_addr = (src_addr_word & 0x0000FFFF) + num_words;
    if (tmp_addr < 0x10000)
    {
        dma_transfer_to_vram(src_addr_word, num_words, vram_offset);
        return;
    }
    u16 w_tmp_size = num_words;
    num_words -= (tmp_addr & 0xffff);
    dma_transfer_to_vram(src_addr_word, num_words, vram_offset);
    u16 w_tmp_offset = vram_offset + (num_words * 2);
    src_addr_word += w_tmp_size;
    num_words = src_addr_word & 0xffff;
    dma_transfer_to_vram(src_addr_word & 0xffff0000, num_words, w_tmp_offset);
}

void clear_plane(enum PlaneId plane)
{
    u16 nametable_offset = NAMETABLE_OFFSET(plane);
    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC, TILE_ATTR_SIZE);
    u16 w_attr = CLEAR_TILE_ATTR(PLANE_PRIORITY(plane));
    u32 l_attr = (w_attr << 16) | w_attr;
    vu32 *pld = (vu32 *)VDP_DATA_PORT;
    for (u8 row = 0; row < SCREEN_HEIGHT_PX/8; row++)
    {
        *(vu32 *)VDP_CTRL_PORT = CMDL_SET_VRAM_ADDR_WR(nametable_offset);

        for (u8 col = 0; col < SCREEN_WIDTH_PX/8/2; col++)
            *pld = l_attr;

        nametable_offset += PLANE_NAMETABLE_ROW_SIZE;
    }
}

void clear_region(u8 left, u8 top, u8 width, u8 height, enum PlaneId plane)
{
    u16 nametable_offset = NAMETABLE_OFFSET(plane) + top * PLANE_NAMETABLE_ROW_SIZE + left * TILE_ATTR_SIZE;
    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC, TILE_ATTR_SIZE);
    u16 w_attr = CLEAR_TILE_ATTR(PLANE_PRIORITY(plane));
    vu16 *pwd = (vu16 *)VDP_DATA_PORT;
    for (u8 row = 0; row < height; row++)
    {
        *(vu32 *)VDP_CTRL_PORT = CMDL_SET_VRAM_ADDR_WR(nametable_offset);

        for (u8 col = 0; col < width; col++)
            *pwd = w_attr;

        nametable_offset += PLANE_NAMETABLE_ROW_SIZE;
    }
}

void set_vertical_scroll(u16 lines)
{
    vu32* plc = (vu32*)VDP_CTRL_PORT;
    vu16* pwd = (vu16*)VDP_DATA_PORT;

    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC, 2);
    *plc = CMDL_SET_VSRAM_ADDR_WR(0);
    *pwd = lines; /* plane B */
    *pwd = lines; /* plane A */
}

void draw_char(char ch, u8 x, u8 y, enum PlaneId plane, u8 color_id)
{
    u16 vram_offset = NAMETABLE_OFFSET(plane) + (y * PLANE_NAMETABLE_ROW_SIZE) + (x * TILE_ATTR_SIZE);
    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC, PLANE_NAMETABLE_ROW_SIZE);
    *(vu32 *)VDP_CTRL_PORT = CMDL_SET_VRAM_ADDR_WR(vram_offset);

    u16 attr = FONT_TILE_ATTR(ch, PLANE_PRIORITY(plane), color_id);
    vu16 *pwd = (vu16 *)VDP_DATA_PORT;
    *pwd = attr;
    *pwd = attr + 1;
}

void draw_string(const char* psz_string, u16 x, u16 y, enum PlaneId plane, u8 color_id)
{
	while (*psz_string)
	{
		draw_char(*psz_string++, x, y, plane, color_id);
		x += FONT_WIDTH;
	}
}

void draw_padded_string(const char *psz_string, u8 length, u16 x, u16 y, enum PlaneId plane, u8 color_id)
{
    bool end_of_string = false;
    char ch = ' ';
    length--;
    for (u8 i = 0; i < length; i++)
    {
        if (end_of_string)
            ch = ' ';
        else
        {
            ch = psz_string[i];
            if (ch == '\0')
            {
                end_of_string = true;
                ch = ' ';
            }
        }
        draw_char(ch, x, y, plane, color_id);
        x += FONT_WIDTH;
    }
    if (end_of_string)
        ch = ' ';
    else
    {
        ch = psz_string[length];
        if (ch == '\0')
            ch = ' ';
        else if (psz_string[length+1] != '\0')
            ch = CHAR_RIGHT_ARROW;
    }
    draw_char(ch, x, y, plane, color_id);
}

void draw_border(u8 left, u8 top, u8 right, u8 bottom, u8 color_id, u8 fs_style)
{
    enum PlaneId plane = fs_style & STYLE_PLANE_MASK;
    u16 nametable_offset = NAMETABLE_OFFSET(plane) + (top * PLANE_NAMETABLE_ROW_SIZE) + (left * TILE_ATTR_SIZE);
    u8 priority = PLANE_PRIORITY(plane);

    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC, TILE_ATTR_SIZE);
    *(vu32 *)VDP_CTRL_PORT = CMDL_SET_VRAM_ADDR_WR(nametable_offset);

	u16 w_attr_left_corner = FONT_TILE_ATTR((fs_style & STYLE_THICK_BORDER ? CHAR_TL_CORNER_D : CHAR_TL_CORNER_S), priority, color_id);
	u16 w_attr_h_border = FONT_TILE_ATTR((fs_style & STYLE_THICK_BORDER ? CHAR_H_BORDER_D : CHAR_H_BORDER_S), priority, color_id);
	u16 w_attr_right_corner = FONT_TILE_ATTR((fs_style & STYLE_THICK_BORDER ? CHAR_TR_CORNER_D : CHAR_TR_CORNER_S), priority, color_id);
	vu16 *pwd = (vu16 *)VDP_DATA_PORT;
	*pwd = w_attr_left_corner; /* left-top corner high tile */

    /* draw top border + left and right corners */
	for (u8 x = left + FONT_WIDTH; x < right; x += FONT_WIDTH)
		*pwd = w_attr_h_border; /* top border high tile */
    *pwd = w_attr_right_corner; /* left-right corner high tile */
    nametable_offset += PLANE_NAMETABLE_ROW_SIZE;
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;
    *plc = CMDL_SET_VRAM_ADDR_WR(nametable_offset);
    *pwd = w_attr_left_corner + 1; /* left-top corner low tile */
    w_attr_h_border++;
	for (u8 x = left + FONT_WIDTH; x < right; x += FONT_WIDTH)
        *pwd = w_attr_h_border; /* top border low tile */
    *pwd = w_attr_right_corner + 1;/* right-top corner low tile */

    /* draw left border */
    u16 w_attr_v_border_hi = FONT_TILE_ATTR((fs_style & STYLE_THICK_BORDER ? CHAR_V_BORDER_D : CHAR_V_BORDER_S), priority, color_id);
    u32 l_attr_v_border = (w_attr_v_border_hi << 16) + w_attr_v_border_hi + 1;
    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC, PLANE_NAMETABLE_ROW_SIZE);
    nametable_offset += PLANE_NAMETABLE_ROW_SIZE;
    *plc = CMDL_SET_VRAM_ADDR_WR(nametable_offset);

    vu32 *pld = (vu32 *)VDP_DATA_PORT;
    for (u8 y = top + FONT_HEIGHT; y < bottom; y += FONT_HEIGHT)
        *pld = l_attr_v_border;

    /* draw right border */
    u8 width = right - left;
    u16 right_border_offset = nametable_offset + width * TILE_ATTR_SIZE;
    *plc = CMDL_SET_VRAM_ADDR_WR(right_border_offset);
    for (u8 y = top + FONT_HEIGHT; y < bottom; y += FONT_HEIGHT)
    {
        *pld = l_attr_v_border;
        nametable_offset += PLANE_NAMETABLE_ROW_SIZE*2;
    }

	/* draw bottom border */
    w_attr_left_corner = FONT_TILE_ATTR((fs_style & STYLE_THICK_BORDER ? CHAR_BL_CORNER_D : CHAR_BL_CORNER_S), priority, color_id);
    w_attr_right_corner = FONT_TILE_ATTR((fs_style & STYLE_THICK_BORDER ? CHAR_BR_CORNER_D : CHAR_BR_CORNER_S), priority, color_id);
    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC, TILE_ATTR_SIZE);
    *plc = VDP_WRITE_VRAM_ADDR(nametable_offset);
    *pwd = w_attr_left_corner; /* left-bottom corner high tile */
    w_attr_h_border--;
    for (u8 x = left + FONT_WIDTH; x < right; x += FONT_WIDTH)
		*pwd = w_attr_h_border; /* bottom border high tile */
    *pwd = w_attr_right_corner; /* right-bottom corner high tile */
    nametable_offset += PLANE_NAMETABLE_ROW_SIZE;
    *plc = VDP_WRITE_VRAM_ADDR(nametable_offset);
    *pwd = w_attr_left_corner + 1; /* left-top corner low tile */
    w_attr_h_border++;
	for (u8 x = left + FONT_WIDTH; x < right; x += FONT_WIDTH)
        *pwd = w_attr_h_border; /* bottom border low tile */
    *pwd = w_attr_right_corner + 1; /* right-bottom corner low tile */

     if (!(fs_style & STYLE_SHADOW))
        return;

    /* draw shadow at bottom */
    *plc = VDP_WRITE_VRAM_ADDR(nametable_offset + (PLANE_WIDTH_TILES + 1) * TILE_ATTR_SIZE);

    for (u8 i = 0; i <= width; i++)
        *pwd = CLEAR_TILE_ATTR(0);

    /* draw shadow at right border */
    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC, PLANE_NAMETABLE_ROW_SIZE);
    *plc = VDP_WRITE_VRAM_ADDR(right_border_offset - PLANE_WIDTH_TILES * TILE_ATTR_SIZE + TILE_ATTR_SIZE);
    for (u8 i = top; i <= bottom; i++)
        *pwd = CLEAR_TILE_ATTR(0);
}

void draw_window(const char* title, u8 title_color, u8 x, u8 y, u8 width, u8 height, u8 border_color, u8 fs_style)
{
	u8 bottom = y + height;

    vu16 *pwd = (vu16 *)VDP_DATA_PORT;
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;
    vu16 *pwc = (vu16 *)VDP_CTRL_PORT;

    enum PlaneId plane = fs_style & STYLE_PLANE_MASK;

	if (fs_style & STYLE_ANIMATED)
	{
        u8 left = x + width / 2 - FONT_WIDTH;
        u8 right = x + width / 2 + (width & 1);

        if (width & 1)
        {
            u8 xpos = left + FONT_WIDTH;
            for (u8 ypos = y + FONT_HEIGHT; ypos < y + height - FONT_HEIGHT; ypos += FONT_HEIGHT)
                draw_char(CHAR_EMPTY, xpos, ypos, plane, border_color);
        }
        draw_border(left, y, right, bottom - FONT_HEIGHT, border_color, fs_style);

        while (left > x)
        {
            /* delay */
            for (int i = 0; i < 2; i++)
                wait_for_vblank();

            /* erase left border */
            for (u8 ypos = y + FONT_HEIGHT; ypos < bottom - FONT_HEIGHT; ypos += FONT_HEIGHT)
                draw_char(CHAR_EMPTY, left, ypos, plane, border_color);

            /* erase right border */
            for (u8 ypos = y + FONT_HEIGHT; ypos < bottom - FONT_HEIGHT; ypos += FONT_HEIGHT)
                draw_char(CHAR_EMPTY, right, ypos, plane, border_color);

            left -= FONT_WIDTH;
            right += FONT_WIDTH;

            draw_border(left, y, right, bottom - FONT_HEIGHT, border_color, fs_style);
        }
	}
	else
	{
		draw_border(x, y, x + width - FONT_WIDTH, bottom - FONT_HEIGHT, border_color, fs_style);

		/* fill interior */
        *pwc = CMDW_SET_REG(VDP_REG_AUTO_INC, TILE_ATTR_SIZE);
        u16 offset = NAMETABLE_OFFSET(plane) + ((y + FONT_HEIGHT) * PLANE_NAMETABLE_ROW_SIZE) + ((x + FONT_WIDTH) * TILE_ATTR_SIZE);
        *plc = CMDL_SET_VRAM_ADDR_WR(offset);

		u8 row_length = width - 2*FONT_WIDTH;
		u16 tile_attrib = FONT_TILE_ATTR(CHAR_EMPTY,PLANE_PRIORITY(plane), border_color);

		for (u8 ypos = y + FONT_HEIGHT; ypos < y + height - FONT_HEIGHT; ypos++)
		{
		    for (u8 i = 0; i < row_length; i++)
                *pwd = tile_attrib;
            offset += PLANE_NAMETABLE_ROW_SIZE;
            *plc = VDP_WRITE_VRAM_ADDR(offset);
		}
	}
	if (title)
	{
		u8 xpos = x + (width - strlen(title)) / 2;
		draw_string(title, xpos, y, plane, title_color);
	}
}

void set_sprite_pos(enum SpriteId id, u16 x_px, u16 y_px)
{
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;
    vu16 *pwd = (vu16 *)VDP_DATA_PORT;

    u16 w_offset = SPRITE_TBL_VRAM_OFFSET + (id * SPRITE_TABLE_ENTRY_SIZE);

    *plc = CMDL_SET_VRAM_ADDR_WR(w_offset);
    *pwd = y_px + 128; /* relative to visible screen */

    *plc = CMDL_SET_VRAM_ADDR_WR(w_offset + 6);
    *pwd = x_px + 128; /* relative to visible screen */
}

void set_sprite_pal(enum SpriteId id, u8 palette_id)
{
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;
    vu16 *pwd = (vu16 *)VDP_DATA_PORT;

    u16 w_offset = SPRITE_TBL_VRAM_OFFSET + (id * SPRITE_TABLE_ENTRY_SIZE) + offsetof(VDPSprite,attribut);

    *plc = CMDL_SET_VRAM_ADDR_RD(w_offset);
    u16 attrib = *pwd;

    VDPSprite spr = { .attribut = attrib };
    spr.palette = palette_id;

    *plc = CMDL_SET_VRAM_ADDR_WR(w_offset);
    *pwd = spr.attribut;
}

void set_sprite_tile(enum SpriteId id, u16 tile_num)
{
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;
    vu16 *pwd = (vu16 *)VDP_DATA_PORT;

    u16 w_offset = SPRITE_TBL_VRAM_OFFSET + (id * SPRITE_TABLE_ENTRY_SIZE) + offsetof(VDPSprite,attribut);

    *plc = CMDL_SET_VRAM_ADDR_RD(w_offset);
    u16 attrib = *pwd;

    VDPSprite spr = { .attribut = attrib };
    spr.tile = SPRITE_TILES_VRAM_OFFSET/TILE_PATTERN_SIZE + tile_num;

    *plc = CMDL_SET_VRAM_ADDR_WR(w_offset);
    *pwd = spr.attribut;
}

void hide_sprite(enum SpriteId id)
{
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;
    vu16 *pwd = (vu16 *)VDP_DATA_PORT;

    u16 w_offset = SPRITE_TBL_VRAM_OFFSET + (id * SPRITE_TABLE_ENTRY_SIZE);

    *plc = CMDL_SET_VRAM_ADDR_WR(w_offset);
    *pwd = 0;

    *plc = CMDL_SET_VRAM_ADDR_WR(w_offset + 6);
    *pwd = 0;
}

void load_font_tile_dword(u8 bitset, u8 foreground_color, u8 background_color)
{
    u16 tile_word = 0;

    for (int bit = 0; bit < 4; bit++)
    {
        tile_word <<= 4;
        if (bitset & 0x80)
            tile_word |= foreground_color;
        else
            tile_word |= background_color;

        bitset <<= 1;
    }

    *(vu16 *)VDP_DATA_PORT = tile_word;
    tile_word = 0;
    for (int bit = 0; bit < 4; bit++)
    {
        tile_word <<= 4;
        if (bitset & 0x80)
            tile_word |= foreground_color;
        else
            tile_word |= background_color;

        bitset <<= 1;
    }
    *(vu16 *)VDP_DATA_PORT = tile_word;
}

void make_font_tiles(const u8 *p_monochrome_font, u8 foreground_color, u8 background_color)
{
    for (int n_char = 0; n_char < FONT_TABLE_SIZE; n_char++)
    {
        for (int i = 0; i < PACKED_FONT_CHAR_SIZE; i++ )
        {
            u8 bitset = *p_monochrome_font++;
            load_font_tile_dword(bitset, foreground_color, background_color);
        }
    }
}

void make_font_tile(const u8* p_monochrome_font, char ch, u8 foreground_color, u8 background_color)
{
    p_monochrome_font += (ch * PACKED_FONT_CHAR_SIZE);
    for (int i = 0; i < PACKED_FONT_CHAR_SIZE; i++ )
    {
        u8 bitset = *p_monochrome_font++;
        load_font_tile_dword(bitset, foreground_color, background_color);
    }
}

u8* load_font()
{
    u8 * p_buffer = (u8*)get_free_buffer();
    aplib_unpack(vga_font, p_buffer);

    *(vu16 *)VDP_CTRL_PORT = CMDW_SET_REG(VDP_REG_AUTO_INC,2);
    *(vu32 *)VDP_CTRL_PORT = CMDL_SET_VRAM_ADDR_WR(VRAM_FONT_TILES_OFFSET);

    make_font_tiles(p_buffer, 1, 2);
    make_font_tiles(p_buffer, 3, 4);
    make_font_tiles(p_buffer, 5, 6);
    return p_buffer;
}

void load_sprites(const u8 *p_font_buffer)
{
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;
    vu16 *pwc = (vu16 *)VDP_CTRL_PORT;
    vu16 *pwd = (vu16 *)VDP_DATA_PORT;

    *pwc = CMDW_SET_REG(VDP_REG_AUTO_INC, 2);
    *plc = CMDL_SET_VRAM_ADDR_WR(SPRITE_TILES_VRAM_OFFSET);

    for (unsigned i = 0; i < sizeof(cursor_tile_pattern) / 2; i++)
        *pwd = ((const u16 *)cursor_tile_pattern)[i];

    for (unsigned i = 0; i < sizeof(lamp_tiles_pattern) / 2; i++)
        *pwd = ((const u16 *)lamp_tiles_pattern)[i];

    make_font_tile(p_font_buffer, CHAR_STAR1, 7, 0 );
    make_font_tile(p_font_buffer, CHAR_STAR2, 7, 0 );
    make_font_tile(p_font_buffer, CHAR_STAR3, 7, 0 );
    make_font_tile(p_font_buffer, CHAR_STAR4, 7, 0 );
    make_font_tile(p_font_buffer, CHAR_STAR5, 7, 0 );

    /* initialize sprite table */
    *plc = CMDL_SET_VRAM_ADDR_WR(SPRITE_TBL_VRAM_OFFSET);
    for (unsigned i = 0; i < sizeof(sprite_table) / 2; i++)
        *pwd = ((const u16 *)sprite_table)[i];

    VDPSprite star_sprite =
    {
        .y = 0x20, /* y=32 */
        .size = SPRITE_SIZE(1,2),
        .link = 0,
        .attribut = TILE_ATTR_FULL(PAL0,/*priority*/1,/*flipV*/0,/*flipH*/0,SPRITE_TILES_VRAM_OFFSET/TILE_PATTERN_SIZE+5),
        .x = 0x20, /* x=32 */
    };
   for (unsigned i = 0; i < STAR_SPRITES_COUNT; i++)
   {
        star_sprite.link = (i == STAR_SPRITES_COUNT-1 ? 0 : (ID_SPRITE_FIRST_STAR + i + 1));
        star_sprite.attribut = TILE_ATTR_FULL(PAL0,/*priority*/1,/*flipV*/0,/*flipH*/0,SPRITE_TILES_VRAM_OFFSET/TILE_PATTERN_SIZE+5+(2*i));
        for (unsigned k = 0; k < sizeof(star_sprite) / 2; k++)
            *pwd = ((const u16 *)&star_sprite)[k];
   }
}

void init_vdp()
{
    vu16 *pwd = (vu16 *)VDP_DATA_PORT;
    vu16 *pwc = (vu16 *)VDP_CTRL_PORT;
    vu32 *plc = (vu32 *)VDP_CTRL_PORT;

    for (int i = 0; i < NUM_VDP_CONTROL_REGISTERS; i++)
    {
        u16 value = vdp_control_registers[i];
        *pwc = value;
        vdp_control_registers_cache[i] = value;
    }

    /* clear VRAM */
    dma_fill_vram(0,0,0);

    /* set address auto increment to 2 */
    *pwc = CMDW_SET_REG(VDP_REG_AUTO_INC,2);

    /* clear vertical scroll RAM (VSRAM) */
    *plc = CMDL_SET_VSRAM_ADDR_WR(0);
    for (int i = 0; i < 0x28; i++)
        *pwd = 0;

    /* load all 4 palettes at once */
    *plc = CMDL_SET_CRAM_ADDR_WR(0);
    for (unsigned i = 0; i < sizeof(palettes)/sizeof(palettes[0]); i++)
        *pwd = palettes[i];

    u8 * p_font_buffer = load_font();
    load_sprites(p_font_buffer);
}
