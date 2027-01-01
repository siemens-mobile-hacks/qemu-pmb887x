/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/modem/charset.h"

#define CHARSET_GSM7_ESCAPE 0x1B
#define CHARSET_GSM7_SIZE 128
#define CHARSET_SIM_ALPHA_UNUSED 0xFF
/* GSM 11.11 Annex B: the markers of the three UCS2 forms. */
#define CHARSET_SIM_UCS2 0x80
#define CHARSET_SIM_UCS2_HALF_PAGE 0x81
#define CHARSET_SIM_UCS2_BASE 0x82
#define CHARSET_REPLACEMENT '?'
#define CHARSET_GSM7_CR 0x0D
#define CHARSET_SEPTETS_PER_7_OCTETS 8
/* 3GPP TS 23.038 section 5: the coding group in bits 7..4, the character set of groups 01xx and 1001 in bits 3..2. */
#define CHARSET_DCS_GROUP_SHIFT 4
#define CHARSET_DCS_GENERAL_GROUP_MASK 0x0C
#define CHARSET_DCS_CODING_SHIFT 2
#define CHARSET_DCS_CODING_MASK 0x03
#define CHARSET_DCS_DATA_8BIT 0x04
#define CHARSET_DCS_UCS2_WITH_LANGUAGE 0x11

static const char *const charset_names[] = {
    [CHARSET_GSM] = "GSM",
    [CHARSET_IRA] = "IRA",
    [CHARSET_UCS2] = "UCS2",
    [CHARSET_HEX] = "HEX",
    [CHARSET_8859_1] = "8859-1",
    [CHARSET_UTF8] = "UTF-8",
};

/* 3GPP TS 23.038 section 6.2.1: the GSM 7 bit default alphabet; 0x1B escapes to the extension table. */
static const gunichar charset_gsm7_default[CHARSET_GSM7_SIZE] = {
    '@', 0x00A3, '$', 0x00A5, 0x00E8, 0x00E9, 0x00F9, 0x00EC,
    0x00F2, 0x00C7, '\n', 0x00D8, 0x00F8, '\r', 0x00C5, 0x00E5,
    0x0394, '_', 0x03A6, 0x0393, 0x039B, 0x03A9, 0x03A0, 0x03A8,
    0x03A3, 0x0398, 0x039E, 0x00A0, 0x00C6, 0x00E6, 0x00DF, 0x00C9,
    ' ', '!', '"', '#', 0x00A4, '%', '&', '\'',
    '(', ')', '*', '+', ',', '-', '.', '/',
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', ':', ';', '<', '=', '>', '?',
    0x00A1, 'A', 'B', 'C', 'D', 'E', 'F', 'G',
    'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O',
    'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W',
    'X', 'Y', 'Z', 0x00C4, 0x00D6, 0x00D1, 0x00DC, 0x00A7,
    0x00BF, 'a', 'b', 'c', 'd', 'e', 'f', 'g',
    'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o',
    'p', 'q', 'r', 's', 't', 'u', 'v', 'w',
    'x', 'y', 'z', 0x00E4, 0x00F6, 0x00F1, 0x00FC, 0x00E0,
};

typedef enum CharsetDcsGroup CharsetDcsGroup;
typedef struct CharsetExtension CharsetExtension;

/* 3GPP TS 23.038 section 5: the CBS coding groups that name a character set other than the GSM default alphabet. */
enum CharsetDcsGroup {
    CHARSET_DCS_GROUP_GENERAL = 0x4,
    CHARSET_DCS_GROUP_UDH = 0x9,
    CHARSET_DCS_GROUP_DATA = 0xF,
};

struct CharsetExtension {
    uint8_t septet;
    gunichar character;
};

/* 3GPP TS 23.038 section 6.2.1.1: the GSM 7 bit default alphabet extension table. */
static const CharsetExtension charset_gsm7_extension[] = {
    { 0x0A, '\f' },
    { 0x14, '^' },
    { 0x28, '{' },
    { 0x29, '}' },
    { 0x2F, '\\' },
    { 0x3C, '[' },
    { 0x3D, '~' },
    { 0x3E, ']' },
    { 0x40, '|' },
    { 0x65, 0x20AC },
};

bool charset_from_name(const char *name, enum Charset *charset) {
    for (size_t i = 0; i < ARRAY_SIZE(charset_names); i++) {
        if (!g_ascii_strcasecmp(name, charset_names[i])) {
            *charset = i;
            return true;
        }
    }
    return false;
}

const char *charset_get_name(enum Charset charset) {
    return charset_names[charset];
}

const char *charset_get_names(void) {
    return "\"GSM\",\"IRA\",\"UCS2\",\"HEX\",\"8859-1\",\"UTF-8\"";
}

static int charset_find_gsm7(gunichar c) {
    for (size_t i = 0; i < CHARSET_GSM7_SIZE; i++) {
        if (charset_gsm7_default[i] == c && i != CHARSET_GSM7_ESCAPE)
            return i;
    }
    return -1;
}

static int charset_find_gsm7_extension(gunichar c) {
    for (size_t i = 0; i < ARRAY_SIZE(charset_gsm7_extension); i++) {
        if (charset_gsm7_extension[i].character == c)
            return charset_gsm7_extension[i].septet;
    }
    return -1;
}

static gunichar charset_get_gsm7_extension(uint8_t septet) {
    for (size_t i = 0; i < ARRAY_SIZE(charset_gsm7_extension); i++) {
        if (charset_gsm7_extension[i].septet == septet)
            return charset_gsm7_extension[i].character;
    }
    return charset_gsm7_default[septet & 0x7F];
}

int charset_unicode_to_gsm7(const gunichar *chars, size_t count, uint8_t *septets, size_t max) {
    size_t size = 0;

    for (size_t i = 0; i < count; i++) {
        int septet = charset_find_gsm7(chars[i]);
        int extension = septet < 0 ? charset_find_gsm7_extension(chars[i]) : -1;
        size_t needed = septet >= 0 ? 1 : 2;

        if (septet < 0 && extension < 0)
            return -1;
        if (size + needed > max)
            return -1;
        if (septet >= 0) {
            septets[size++] = septet;
        } else {
            septets[size++] = CHARSET_GSM7_ESCAPE;
            septets[size++] = extension;
        }
    }
    return size;
}

size_t charset_gsm7_to_unicode(const uint8_t *septets, size_t count, gunichar *chars, size_t max) {
    size_t size = 0;

    for (size_t i = 0; i < count && size < max; i++) {
        uint8_t septet = septets[i] & 0x7F;

        if (septet == CHARSET_GSM7_ESCAPE && i + 1 < count) {
            chars[size++] = charset_get_gsm7_extension(septets[++i] & 0x7F);
        } else {
            chars[size++] = charset_gsm7_default[septet];
        }
    }
    return size;
}

size_t charset_pack_gsm7(const uint8_t *septets, size_t count, unsigned fill_bits, uint8_t *data) {
    size_t bits = fill_bits;
    size_t size = DIV_ROUND_UP(fill_bits + count * 7, 8);

    memset(data, 0, size);
    for (size_t i = 0; i < count; i++, bits += 7) {
        uint16_t value = (uint16_t) (septets[i] & 0x7F) << (bits % 8);

        data[bits / 8] |= value;
        if ((bits % 8) > 1)
            data[bits / 8 + 1] |= value >> 8;
    }
    return size;
}

void charset_unpack_gsm7(const uint8_t *data, size_t count, unsigned fill_bits, uint8_t *septets) {
    size_t bits = fill_bits;

    for (size_t i = 0; i < count; i++, bits += 7) {
        uint16_t value = data[bits / 8];

        if ((bits % 8) > 1)
            value |= (uint16_t) data[bits / 8 + 1] << 8;
        septets[i] = (value >> (bits % 8)) & 0x7F;
    }
}

size_t charset_pad_ussd(uint8_t *septets, size_t count) {
    size_t last_septets = count % CHARSET_SEPTETS_PER_7_OCTETS;
    bool ends_with_cr = count > 0 && last_septets == 0 && septets[count - 1] == CHARSET_GSM7_CR;

    if (last_septets == CHARSET_SEPTETS_PER_7_OCTETS - 1 || ends_with_cr)
        septets[count++] = CHARSET_GSM7_CR;
    return count;
}

size_t charset_unpack_ussd(const uint8_t *data, size_t size, uint8_t *septets) {
    size_t count = size * 8 / 7;

    charset_unpack_gsm7(data, count, 0, septets);
    if (count > 0 && count % CHARSET_SEPTETS_PER_7_OCTETS == 0 && septets[count - 1] == CHARSET_GSM7_CR)
        count--;
    return count;
}

enum CharsetCoding charset_get_cbs_coding(uint8_t dcs) {
    enum CharsetCoding coding = (dcs >> CHARSET_DCS_CODING_SHIFT) & CHARSET_DCS_CODING_MASK;
    uint8_t group = dcs >> CHARSET_DCS_GROUP_SHIFT;

    if ((group & CHARSET_DCS_GENERAL_GROUP_MASK) == CHARSET_DCS_GROUP_GENERAL || group == CHARSET_DCS_GROUP_UDH) {
        return coding == CHARSET_CODING_8BIT || coding == CHARSET_CODING_UCS2 ? coding : CHARSET_CODING_GSM7;
    } else if (group == CHARSET_DCS_GROUP_DATA) {
        return (dcs & CHARSET_DCS_DATA_8BIT) ? CHARSET_CODING_8BIT : CHARSET_CODING_GSM7;
    } else if (dcs == CHARSET_DCS_UCS2_WITH_LANGUAGE) {
        return CHARSET_CODING_UCS2;
    }
    return CHARSET_CODING_GSM7;
}

void charset_append_hex(GString *text, const uint8_t *data, size_t size) {
    for (size_t i = 0; i < size; i++)
        g_string_append_printf(text, "%02X", data[i]);
}

int charset_parse_hex(const char *text, uint8_t *data, size_t max) {
    size_t length = strlen(text);

    if (length % 2 || length / 2 > max)
        return -1;
    for (size_t i = 0; i < length; i += 2) {
        int high = g_ascii_xdigit_value(text[i]);
        int low = g_ascii_xdigit_value(text[i + 1]);

        if (high < 0 || low < 0)
            return -1;
        data[i / 2] = (high << 4) | low;
    }
    return length / 2;
}

/* 3GPP TS 27.007 section 5.5: UCS2 and HEX are strings of hexadecimal digits, four or two per character. */
int charset_te_to_unicode(enum Charset charset, const char *text, gunichar *chars, size_t max) {
    size_t count = 0;
    size_t length = strlen(text);

    switch (charset) {
        case CHARSET_UCS2:
            if (length % 4)
                return -1;
            for (size_t i = 0; i < length; i += 4) {
                uint8_t pair[2];
                g_autofree char *digits = g_strndup(&text[i], 4);
                if (count == max || charset_parse_hex(digits, pair, sizeof(pair)) < 0)
                    return -1;
                chars[count++] = (pair[0] << 8) | pair[1];
            }
            return count;
        case CHARSET_HEX:
        case CHARSET_GSM: {
            g_autofree uint8_t *septets = g_malloc(length + 1);
            int size = length;
            if (charset == CHARSET_HEX) {
                size = charset_parse_hex(text, septets, length);
            } else {
                memcpy(septets, text, length);
            }
            if (size < 0)
                return -1;
            for (int i = 0; i < size; i++) {
                if (septets[i] & 0x80)
                    return -1;
            }
            return charset_gsm7_to_unicode(septets, size, chars, max);
        }
        case CHARSET_UTF8: {
            if (!g_utf8_validate(text, -1, NULL))
                return -1;
            for (const char *p = text; *p && count < max; p = g_utf8_next_char(p))
                chars[count++] = g_utf8_get_char(p);
            return count;
        }
        case CHARSET_IRA:
        case CHARSET_8859_1:
            for (size_t i = 0; i < length && count < max; i++) {
                uint8_t c = text[i];
                if (charset == CHARSET_IRA && c > 0x7F)
                    return -1;
                chars[count++] = c;
            }
            return count;
    }
    return -1;
}

void charset_unicode_to_te(enum Charset charset, const gunichar *chars, size_t count, GString *text) {
    for (size_t i = 0; i < count; i++) {
        gunichar c = chars[i];
        uint8_t septets[2];
        int size;

        switch (charset) {
            case CHARSET_UCS2:
                g_string_append_printf(text, "%04X", c > 0xFFFF ? CHARSET_REPLACEMENT : c);
                break;
            case CHARSET_HEX:
            case CHARSET_GSM:
                size = charset_unicode_to_gsm7(&c, 1, septets, sizeof(septets));
                if (size < 0) {
                    septets[0] = CHARSET_REPLACEMENT;
                    size = 1;
                }
                if (charset == CHARSET_HEX) {
                    charset_append_hex(text, septets, size);
                } else {
                    g_string_append_len(text, (const char *) septets, size);
                }
                break;
            case CHARSET_UTF8:
                g_string_append_unichar(text, c);
                break;
            case CHARSET_IRA:
                g_string_append_c(text, c <= 0x7F ? c : CHARSET_REPLACEMENT);
                break;
            case CHARSET_8859_1:
                g_string_append_c(text, c <= 0xFF ? c : CHARSET_REPLACEMENT);
                break;
        }
    }
}

size_t charset_decode_sim_alpha(const uint8_t *data, size_t size, gunichar *chars, size_t max) {
    size_t count = 0;

    if (size && data[0] == CHARSET_SIM_UCS2) {
        for (size_t i = 1; i + 1 < size && count < max; i += 2) {
            uint16_t c = (data[i] << 8) | data[i + 1];
            if (c == 0xFFFF)
                break;
            chars[count++] = c;
        }
        return count;
    }

    bool is_half_page = size >= 3 && data[0] == CHARSET_SIM_UCS2_HALF_PAGE;
    bool is_base = size >= 4 && data[0] == CHARSET_SIM_UCS2_BASE;
    if (is_half_page || is_base) {
        size_t length = data[1];
        uint16_t base = is_half_page ? data[2] << 7 : (data[2] << 8) | data[3];
        size_t start = is_half_page ? 3 : 4;
        for (size_t i = 0; i < length && start + i < size && count < max; i++) {
            uint8_t octet = data[start + i];
            chars[count++] = (octet & 0x80) ? base + (octet & 0x7F) : charset_gsm7_default[octet];
        }
        return count;
    }

    size_t length = 0;
    while (length < size && data[length] != CHARSET_SIM_ALPHA_UNUSED)
        length++;
    return charset_gsm7_to_unicode(data, length, chars, max);
}

/* GSM 11.11 Annex B: a record holding only GSM default alphabet characters uses none of the UCS2 forms. */
bool charset_encode_sim_alpha(const gunichar *chars, size_t count, uint8_t *data, size_t size) {
    memset(data, CHARSET_SIM_ALPHA_UNUSED, size);
    int septets = charset_unicode_to_gsm7(chars, count, data, size);
    if (septets >= 0)
        return true;

    memset(data, CHARSET_SIM_ALPHA_UNUSED, size);
    if (1 + count * 2 > size)
        return false;
    data[0] = CHARSET_SIM_UCS2;
    for (size_t i = 0; i < count; i++) {
        if (chars[i] > 0xFFFF)
            return false;
        data[1 + i * 2] = chars[i] >> 8;
        data[2 + i * 2] = chars[i];
    }
    return true;
}
