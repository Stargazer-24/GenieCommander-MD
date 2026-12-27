# include "exec_from_ram.h"

# include "common.h"
# include "mem.h"

# include <memory.h>


# define FLAG_CODES_VALID_MASK  ((1 << NUM_CODES)-1)
# define FLAG_FIX_CHECKSUM      (1 << NUM_CODES)

extern void *download_codes_proc;
extern u16 download_codes_end;

extern void *upload_codes_and_launch_proc;
extern u16 upload_codes_and_launch_end;

extern void *read_rom_header_proc;
extern u16 read_rom_header_end;

extern void *calculate_checksum_proc;
extern u16 calculate_checksum_end;

extern void *is_cold_start_proc;
extern u8 is_cold_start_end;

typedef u8 (*DOWNLOAD_CODES)(void *dest_addr, u32 num_codes);
typedef void (*UPLOAD_CODES_AND_LAUNCH)(const void *p_bin_codes, u32 flags, u32 num_codes);
typedef void (*READ_ROM_HEADER)(void *p_rom_header);
typedef u16 (*CALCULATE_CHECKSUM)(u32 from, u32 to);
typedef u8 (*IS_COLD_START)();

u8 download_codes(void *p_bin_codes)
{
    void *ptr = get_free_buffer();
    memcpy(ptr, &download_codes_proc, (size_t)&download_codes_end - (size_t)&download_codes_proc);
    DI();
    DOWNLOAD_CODES pf_download_codes = (DOWNLOAD_CODES)ptr;
    u8 fs_valid_codes = pf_download_codes(p_bin_codes, NUM_CODES);
    EI();
    return fs_valid_codes;
}

void upload_codes_and_launch(const void *p_bin_codes, u8 fs_valid_codes, bool fix_checksum) //no return
{
    DI();
    void *ptr = get_free_buffer();
    memcpy(ptr, &upload_codes_and_launch_proc, (size_t)&upload_codes_and_launch_end-(size_t)&upload_codes_and_launch_proc);
    UPLOAD_CODES_AND_LAUNCH pf_upload_codes_and_launch = (UPLOAD_CODES_AND_LAUNCH)ptr;
    u32 flags = fs_valid_codes & FLAG_CODES_VALID_MASK;
    if (fix_checksum)
        flags |= FLAG_FIX_CHECKSUM;
    pf_upload_codes_and_launch(p_bin_codes, flags, NUM_CODES);
}

void read_rom_header( struct RomHeader *p_header)
{
    void *ptr = get_free_buffer();
    memcpy(ptr, &read_rom_header_proc, (size_t)&read_rom_header_end - (size_t)&read_rom_header_proc);
    READ_ROM_HEADER pf_read_header = (READ_ROM_HEADER)ptr;
    DI();
    pf_read_header(p_header);
    EI();
}

u16 calculate_checksum(u32 from, u32 to)
{
    void *ptr = get_free_buffer();
    memcpy(ptr, &calculate_checksum_proc, (size_t)&calculate_checksum_end - (size_t)&calculate_checksum_proc);
    CALCULATE_CHECKSUM pf_calculate_checksum = (CALCULATE_CHECKSUM)ptr;
    DI();
    u16 result = pf_calculate_checksum(from, to);
    EI();
    return result;
}

u8 is_cold_start()
{
    void *ptr = get_free_buffer();
    memcpy(ptr, &is_cold_start_proc, (size_t)&is_cold_start_end - (size_t)&is_cold_start_proc);
    IS_COLD_START pf_is_cold_start = (IS_COLD_START)ptr;
    DI();
    u8 result = pf_is_cold_start();
    EI();
    return result;
}
