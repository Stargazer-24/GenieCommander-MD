# include "codes.h"

# define CODE_CHAR_BIT_LEN  5
# define CODE_CHAR_BIT_MASK ((1 << CODE_CHAR_BIT_LEN)-1)

static const char alphabet[] =
{
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'J', 'K',
    'L', 'M', 'N', 'P', 'R', 'S', 'T', 'V', 'W', 'X', 'Y',  'Z',
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9'
};

char alphabet_char_by_index(u8 index)
{
    if (index < sizeof(alphabet))
        return alphabet[index];
    return INVALID_CHAR;
}

void code_to_string(const char *ps_text_code, char *p_buffer)
{
    for (u8 i = 0; i < TEXTUAL_CODE_LEN/2; i++)
        *p_buffer++ = *ps_text_code++;
    *p_buffer++ = '-';
    for (u8 i = 0; i < TEXTUAL_CODE_LEN/2; i++)
        *p_buffer++ = *ps_text_code++;
    *p_buffer = '\0';
}

static bool is_valid_char(char ch)
{
    if (ch == INVALID_CHAR)
        return false;
    if (ch >= '0' && ch <= '9')
        return true;
    if (ch < 'A' || ch > 'Z')
        return false;
    if (ch == 'I' || ch == 'O' || ch == 'Q' || ch == 'U')
        return false;
    return true;
}

static u8 encode_char(char ch)
{
    if (ch >= '0' && ch <= '9')
        return ch - '0' + 0x16;
    if (ch >= 'A' && ch <= 'H')
        return ch - 'A';
    if (ch >= 'J' && ch <= 'N')
        return ch - 'A' - 1;
    if (ch == 'P')
        return ch - 'A' - 2;
    if (ch >= 'R' && ch <= 'T')
        return ch - 'A' - 3;
    return ch - 'A' - 4;
}

static char decode_char(u8 value)
{
    if (value >= encode_char('0') && value <= encode_char('9'))
        return value - 0x16 + '0';
    if (value <= encode_char('H'))
        return value + 'A';
    if (value >= encode_char('J') && value <= encode_char('N'))
        return value + 'A' + 1;
    if (value == encode_char('P'))
        return value + 'A' + 2;
    if (value >= encode_char('R') && value <= encode_char('T'))
        return value + 'A' + 3;
    return value + 'A' + 4;
}

bool is_valid_bin_code(const struct BinaryCode *p_bin_code)
{
    u32 addr = p_bin_code->address;
    if (addr == 0 || (addr & 1) || addr >= 0x400000)
        return false;

    return true;
}

bool is_empty_textual_code(const struct  TextualCode *p_text_code)
{
    for (u8 i = 0; i < TEXTUAL_CODE_LEN; i++)
    {
        if (p_text_code->text[i] != INVALID_CHAR)
            return false;
    }
    return true;
}

bool is_equal_textual(const struct TextualCode *p_code1, const struct TextualCode *p_code2)
{
    const char *p1 = p_code1->text;
    const char *p2 = p_code2->text;

    for (int i = TEXTUAL_CODE_LEN; i > 0; i--)
    {
        if (*p1++ != *p2++)
            return false;
    }
    return true;
}

void clear_bin_code(struct BinaryCode *p_bin_code)
{
    p_bin_code->address = 0;
    p_bin_code->value = 0;
}

void clear_textual_code(struct TextualCode *p_text_code)
{
    for (int i = 0; i < TEXTUAL_CODE_LEN; i++)
        p_text_code->text[i] = INVALID_CHAR;
}

static struct BinaryCode reverse_transform(const struct BinaryCode *p_bin_code)
{
    struct BinaryCode result = *p_bin_code;
    u32 tmp = result.address;
    result.address = (result.address & 0xFF0000) | result.value;
    result.address = (result.address >> 16) | (result.address << 16);
    result.address = (result.address & 0xFF0000) | (tmp & 0xFFFF);
    u8 lo_byte = (u8)tmp;
    tmp = (tmp >> 16) | (tmp << 16);
    result.address = (result.address & 0xFFFF00) | (tmp & 0xFF);
    result.value = rol16(result.value, 8);
    result.value = (result.value & 0xFF00) | rol8(result.value & 0xFF, 3);
    result.value = rol16(result.value, 8);
    result.value = (result.value & 0xFF00) | lo_byte;
    return result;
}

void bin2textual(const struct BinaryCode *p_bin_code, struct TextualCode * p_text_code)
{
    struct BinaryCode bin_code = reverse_transform(p_bin_code);

    char* ptr = &(p_text_code->text[TEXTUAL_CODE_LEN-1]);
    u16 value = bin_code.value;
    for (int i = 0; i < 3; i++)
    {
        *ptr-- = decode_char(value & CODE_CHAR_BIT_MASK);
        value >>= CODE_CHAR_BIT_LEN;
    }

    u32 addr = bin_code.address;
    value |= (u16)addr << 1;
    *ptr-- = decode_char(value & CODE_CHAR_BIT_MASK);

    addr >>= 4;
    for (int i = 0; i < 4; i++)
    {
        *ptr-- = decode_char(addr & CODE_CHAR_BIT_MASK);
        addr >>= CODE_CHAR_BIT_LEN;
    }
}

static void transform(struct BinaryCode *p_bin_code)
{
    u16 value = p_bin_code->value;
    u32 addr = p_bin_code->address;

    u8 lo_byte = (u8)value;
    value = rol16(value, 8);
    value = (value & 0xFF00) | ror8((u8)value, 3);
    value = rol16(value, 8);
    u32 tmp = (addr >> 16) | (addr << 16);
    value = (value & 0xFF00) | (tmp & 0xFF);
    addr = (addr & 0xFFFF00) | lo_byte;
    addr = (addr & 0x00FFFF) | (tmp & 0xFF0000);

    p_bin_code->value = value;
    p_bin_code->address = addr;
}

bool textual2bin(const struct TextualCode *p_text_code, struct BinaryCode *p_bin_code)
{
    u32 addr = 0;
    u16 value = 0;
    for (u8 i = 0; i < TEXTUAL_CODE_LEN; i++)
    {
        for (u8 bit = 0; bit < CODE_CHAR_BIT_LEN; bit++)
        {
            addr <<= 1;
            addr |= ((value & 0x8000) ? 1 : 0);
            value <<= 1;
        }

        char ch = p_text_code->text[i];
        if (!is_valid_char(ch))
            return false;

        value |= encode_char(ch);
    }
    p_bin_code->address = addr;
    p_bin_code->value = value;
    transform(p_bin_code);
    return  true;
}
