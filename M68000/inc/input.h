# ifndef _INPUT_H_
# define _INPUT_H_

# include <types.h>

# define ADDR_JOY1_DATA_B       0xA10003
# define ADDR_JOY2_DATA_B       0xA10005
# define ADDR_JOY1_CONTROL_B    0xA10009
# define ADDR_JOY2_CONTROL_B    0xA1000B

# define BUTTON_MASK_UP         0x01
# define BUTTON_MASK_DOWN       0x02
# define BUTTON_MASK_LEFT       0x04
# define BUTTON_MASK_RIGHT      0x08
# define BUTTON_MASK_B          0x10
# define BUTTON_MASK_C          0x20
# define BUTTON_MASK_A          0x40
# define BUTTON_MASK_START      0x80
# define BUTTON_MASK_ALL        0xFF
# define BUTTON_NONE            0xFF

# define IS_DOWN(button, mask)  (((button) & (mask)) != (mask))


void init_input();
u8 read_joypads();


# endif /* _INPUT_H_ */
