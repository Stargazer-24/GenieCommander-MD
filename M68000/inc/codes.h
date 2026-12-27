# ifndef _CODES_H_
# define _CODES_H_

# include <types.h>

# define TEXTUAL_CODE_LEN   8
# define INVALID_CHAR       '\0'

# pragma pack(push,2)
struct BinaryCode
{
    u32 address;
    u16 value;
};
# pragma pack(pop)

struct TextualCode
{
    char text[TEXTUAL_CODE_LEN];
};

char alphabet_char_by_index(u8 index);
void code_to_string(const char *ps_text_code, char *p_buffer);

bool is_valid_bin_code(const struct BinaryCode *p_bin_code);
bool is_empty_textual_code(const struct TextualCode *p_text_code);
bool is_equal_textual(const struct TextualCode *p_code1, const struct TextualCode *p_code2);

void clear_bin_code(struct BinaryCode *p_bin_code);
void clear_textual_code(struct TextualCode *p_text_code);

void bin2textual(const struct BinaryCode *p_bin_code, struct TextualCode *p_text_code);
bool textual2bin(const struct TextualCode *p_text_code, struct BinaryCode *p_bin_code);

# endif /* _CODES_H_ */
