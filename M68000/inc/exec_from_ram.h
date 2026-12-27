# ifndef _EXEC_FROM_RAM_H_
# define _EXEC_FROM_RAM_H_

# include <types.h>

# pragma pack(push,1)
struct RomHeader
{
    char s_hardware[0x10];
    char s_company_date[0x10];
    char s_domestic_title[0x30];
    char s_overseas_title[0x30];
    char s_serial[14];
    u16 w_checksum;
    char s_io_info[0x10];
    u32 dw_rom_start_addr;
    u32 dw_rom_end_addr;
    u32 dw_ram_start_addr;
    u32 dw_ram_end_addr;
    u8 ext_ram_data[4];
    u32 dw_cart_ram_start_addr;
    u32 dw_cart_ram_end_addr;
    char s_modem_info[12];
    u8 _reserved1[40];
    char s_regions[3];
    u8 _reserved2[13];
};
# pragma pack(pop)

/* subroutines to be executed from RAM */
u8 download_codes(void *p_bin_codes);
void upload_codes_and_launch(const void *p_bin_codes, u8 fs_valid_codes, bool fix_checksum); //no return
void read_rom_header( struct RomHeader *p_header);
u16 calculate_checksum(u32 from, u32 to);
u8 is_cold_start();

# endif /* _RAM_SUBS_H_ */
