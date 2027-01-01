/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 3GPP TS 27.007 section 5.5: the TE character sets of +CSCS. */
enum Charset {
    CHARSET_GSM,
    CHARSET_IRA,
    CHARSET_UCS2,
    CHARSET_HEX,
    CHARSET_8859_1,
    CHARSET_UTF8,
};

/* 3GPP TS 23.038 section 5: the character sets of a data coding scheme; a reserved one means the default alphabet. */
enum CharsetCoding {
    CHARSET_CODING_GSM7,
    CHARSET_CODING_8BIT,
    CHARSET_CODING_UCS2,
};

bool charset_from_name(const char *name, enum Charset *charset);
const char *charset_get_name(enum Charset charset);
const char *charset_get_names(void);

/* Converts TE text to Unicode; returns the number of characters, or -1 on text the character set cannot hold. */
int charset_te_to_unicode(enum Charset charset, const char *text, gunichar *chars, size_t max);
void charset_unicode_to_te(enum Charset charset, const gunichar *chars, size_t count, GString *text);

/* GSM 11.11 Annex B: an alpha field in the GSM default alphabet or one of the three UCS2 forms. */
size_t charset_decode_sim_alpha(const uint8_t *data, size_t size, gunichar *chars, size_t max);
bool charset_encode_sim_alpha(const gunichar *chars, size_t count, uint8_t *data, size_t size);

/* 3GPP TS 23.038 section 6.2.1: characters to septets with the extension table, and back. */
int charset_unicode_to_gsm7(const gunichar *chars, size_t count, uint8_t *septets, size_t max);
size_t charset_gsm7_to_unicode(const uint8_t *septets, size_t count, gunichar *chars, size_t max);

/* 3GPP TS 23.038 section 6.1.2.1.1: septets packed into octets, the first septet in the low bits. */
size_t charset_pack_gsm7(const uint8_t *septets, size_t count, unsigned fill_bits, uint8_t *data);
void charset_unpack_gsm7(const uint8_t *data, size_t count, unsigned fill_bits, uint8_t *septets);

/*
 * 3GPP TS 23.038 section 6.1.2.3.1: a USSD string of @count septets gets a CR where seven spare bits would read as '@';
 * the CR may take one more septet. The receiver drops a final CR on an octet boundary.
 */
size_t charset_pad_ussd(uint8_t *septets, size_t count);
size_t charset_unpack_ussd(const uint8_t *data, size_t size, uint8_t *septets);

/* 3GPP TS 23.038 section 5: the character set of a cell broadcast or USSD data coding scheme. */
enum CharsetCoding charset_get_cbs_coding(uint8_t dcs);

void charset_append_hex(GString *text, const uint8_t *data, size_t size);
/* Returns the number of bytes, or -1 when text is not an even number of hexadecimal digits. */
int charset_parse_hex(const char *text, uint8_t *data, size_t max);
