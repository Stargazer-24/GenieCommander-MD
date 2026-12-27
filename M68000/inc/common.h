# ifndef _COMMON_H_
# define _COMMON_H_

# define PROGRAM_VERSION "1.0"
# define NUM_CODES 6

# include <types.h>

# define DI() asm volatile("move #0x2700,%sr");
# define EI() asm volatile("move #0x2000,%sr");
# define INVALID_CHECKSUM 0

# define ARRAY_SIZE(arr) (sizeof(arr)/sizeof(arr[0]))

# ifndef offsetof
    # define offsetof(s,m) ((unsigned)&(((s*)0)->m))
# endif

struct CursorPos
{
    u8 x;
    u8 y;
};

/* from tools.h */
void aplib_unpack(const u8 *src, u8* dest);

# endif /* _COMMON_H_ */
