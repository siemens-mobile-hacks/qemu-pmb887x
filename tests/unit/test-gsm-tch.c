/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/gsm/gsm-amr.h"

#define STEALING_FLAG_BIT 57
#define STEALING_FLAG_BITS 2

typedef struct HexVector HexVector;
typedef struct TCHVector TCHVector;

/* Hexadecimal digits with the first bit in the most significant one. */
struct HexVector {
    const char *bits;
    const char *bursts[GSM_TCH_DATA_BLOCK_BURSTS];
};

struct TCHVector {
    const char *speech;
    const char *bursts[GSM_TCH_BLOCK_BURSTS];
};

/* libosmocoding of the Osmocom project codes the vectors below into these bursts. */
static const TCHVector TCH_FR_VECTOR = {
    .speech =
        "0100100011010110010000100010101100011000010000111010110101111000110111010111111111101100010101111010"
        "0011010100111111001111011000010000100101010101001001010011101100101011101110111100010110101001101011"
        "010011000001111011001010000111110011100010010100011011100000",
    .bursts = {
        "0010100000001000101000100010100000100010101010001010101000"
        "0010000010001010001010000000100000001000000000001000100000",
        "0010101010100000000000000000101000101010101000000010101000"
        "0000101010001000100000000000101000000000000000100000100010",
        "1010101010101000000000100010000010101010101000001010100010"
        "0010001010101000101000000000101000100000001000001010100000",
        "0010001010001010101000101000101000001000000010100000100010"
        "0000000000000000001010000000100010100010000000100000101000",
        "0101010100000100010000010000000100010000000000000101000000"
        "0001010001000001000001010001000100000001000100010000000100",
        "0001000101010000000000010101000101010100010000010001010100"
        "0001010000000100010000010101010100010000000100010000000100",
        "0101010001000100010101000001000000010101000000010101010000"
        "0100000001000101010001000001010100000001010101010001010101",
        "0100010001000001010001000000010001010000000001000000000100"
        "0001000000000000000101010000010001010001000101010100010100",
    },
};
static const TCHVector TCH_EFR_VECTOR = {
    .speech =
        "1000001101101101101111011010111111011110111011010110110100101011101011101100101111001100101101011100"
        "1110111000000001000010010001111100010111111101000101010100110000100001001111100111010010110001101110"
        "00111100100101111000011010011001000110010010",
    .bursts = {
        "1000101000101000000010001000101010001010101010101000100010"
        "0010100000101010000000001010101010101000000010101010101010",
        "1010101000001000000010100010100000000000000010100010100010"
        "0010000010001000101000100000000010101010101010101010001000",
        "1010001010000000101000101000101010001010100000101010101010"
        "0010001000001000101000101010000010100010101000000000100000",
        "0000001000000000000010101000001010101000001010000010000010"
        "0000100000000010100010100010101010001010100000100010000000",
        "0001000100010001000001010101000001010100000000010001010100"
        "0100010100000100010001000001010101010100000101010001000100",
        "0101000000010100000000000101000000000001010100010000000000"
        "0100000101010001010101000001000101000101010000000001010100",
        "0101010100000001000000010000000001000001010000010101010000"
        "0001010100000101010001000101010000000101000001000100000000",
        "0101010100010101000101000101000101000000000100000100000000"
        "0100000001010000010000000000010100010101000000000100000101",
    },
};
static const uint8_t FACCH_VECTOR_BLOCK[GSM_XCCH_BLOCK_BYTES] = {
    0x79, 0x2a, 0x2c, 0x5e, 0x65, 0x02, 0x56, 0xbc, 0x12, 0x19, 0x9d, 0x11, 0x8b, 0x4d, 0x4f, 0x22, 0xe9, 0xd6,
    0x1c, 0x8e, 0xbf, 0x65, 0xd6,
};
static const char *const FACCH_VECTOR_BURSTS[GSM_TCH_BLOCK_BURSTS] = {
    "1000000000100000001000101000001010000010100000000000100010"
    "1010000010101000101000100010000010001010100000100000101000",
    "1000001000001010101000100000100010100000001000001000101000"
    "1010100000100000100000000000101000100000101000100000001000",
    "1000001000000000100010001010100000101010001000100000101010"
    "1000001010101000101010101000100010101010100000000000101000",
    "0000001000101010101010100010101010000010101010100000000000"
    "1010100010100000000000101010101000000010001010001000000010",
    "0001000101000101000000010100000100000000000100000100000101"
    "0000000101010000000001010100010101010000000001000000010101",
    "0001010000000000000001010001010100000000010001010101010001"
    "0100000100000100000000010000010000010100010101010100000101",
    "0001000001000001010001010000010000000101000000010101000001"
    "0101010101010100000001000000000000010000010000000100000101",
    "0100000100000000000101010000000000000000000000010001000001"
    "0101000101010101000100000001010001000000000101010101000101",
};

/*
 * An unvoiced frame and a voiced one. libosmocoding has the bits 6 and 8 of LPC 2 the other way round than table 3a of
 * 45.003, so they are equal in the unvoiced frame.
 */
static const HexVector TCH_HS_VECTORS[] = {
    {
        .bits = "07f61a5204ef702993be790823ff",
        .bursts = {
            "0a208a8a28880880088a880a28000",
            "2200a0a028882000020aaa80280a8",
            "04404404544545001140005051050",
            "00545151445040115015450410455",
        },
    },
    {
        .bits = "a2a160eee4565124066714931f93",
        .bursts = {
            "280220a20202aa0aaa00a8a202aaa",
            "a2a20aa202808808220220a28aaa2",
            "00441544144050015454515544050",
            "40051045541111105511105401450",
        },
    },
};
static const HexVector FACCH_HS_VECTOR = {
    .bits = "df4b5b714899e715e308ae534dbbabf8061f36162d38f2",
    .bursts = {
        "800a0a00080880a82880aa2aaa0aa",
        "0808a0a0202820aa02a2a8822808a",
        "5d7bcd9b35d068e4b84c1cad5af2a",
        "d767a4b6da498978650bd01a1f823",
        "50151445045414454544555401511",
        "01400415450405545445140440414",
    },
};
static const HexVector TCH_DATA_VECTORS[] = {
    {
        .bits = "300b9e199b4898a13722db62dce0184f525df10d4f9f8af9be1e01e7505f",
        .bursts = {
            "00000000000000100000000000000",
            "80000000020000080003000000000",
            "00001800010000180001000070000",
            "8000180002c0000c0002000030000",
            "480001000020000e0000a00004000",
            "3400040000600000800030000a000",
            "160003c000480001c00040000b000",
            "05000140001400008000040001000",
            "01800020000c0000f000180001c00",
            "02c00070000800004800040000400",
            "01400000000000000000028000500",
            "0080001a0003c0001000020000200",
            "005000030001e000080001e000000",
            "001c00038000d0000180001000060",
            "00080000400048000200000800000",
            "0008000180003c000000002000060",
            "0000000010000c0000c0000000020",
            "0003c000380002000018000100014",
            "00014000040002800034000300003",
            "00004000000000800000000300005",
            "0000400004000100000c000180001",
            "00002000040000000000000080001",
        },
    },
    {
        .bits = "96ea7d7753b168f8b4a8dc3aa20ab263568be4820d578584b23e93b7079e0f1297de78d54",
        .bursts = {
            "80001000020000100002000000000",
            "00001000000000100001000060000",
            "40000800018000140003000040000",
            "e0000a00038000180000800068000",
            "2000030000000008000100003c000",
            "18000680005000040000400010000",
            "160001c0003000030000300004000",
            "070000c000380000a000040007800",
            "058000b0001600000000020000c00",
            "03400018000200003000040000000",
            "00400004000480001c00048000f00",
            "0040001a0000c0000000014000180",
            "0060000a00006000000000c000000",
            "000800000000f0000180001000140",
            "000200010000580000800078000e0",
            "000c0000c0000c000140002000030",
            "00000000600008000010001a00004",
            "0001c00040000800002800040000a",
            "00008000000002800034000500001",
            "00004000140001800010000300005",
            "00002000000001800000000100002",
            "00000000040000800004000000001",
        },
    },
};
/* The codec mode N has the mode indication N % 4 and the mode command N / 2. */
static const HexVector TCH_AFS_VECTORS[GSM_AMR_MODES] = {
    {
        .bits = "ae20bc83b75dff1588609f22",
        .bursts = {
            "08280282a80a28082aa022a82a02a",
            "0a08a20228a2a20a00282a22a0aa8",
            "a822aa00828a28888022a00a0880a",
            "a000888a002a000200802008200a8",
            "44444101514101141104041115041",
            "41015055005010004010150414400",
            "44450510144104041454004100101",
            "00104441044145140044015114545",
        },
    },
    {
        .bits = "74e06af47eb4b164a9bc64ddb8",
        .bursts = {
            "22a0a20882a0820a222000aa28a28",
            "2a880280aa028208a222a8aa8220a",
            "0822a2a20aaa2a0888088220a0a0a",
            "808288a208228008a2a8a820aaaa8",
            "15514051505545011411510501541",
            "10400155444014110144051050511",
            "45454044144410045104104151005",
            "44441445005140101055511010540",
        },
    },
    {
        .bits = "6ba352846cc07322b940939821e954",
        .bursts = {
            "0220a200000a0802a2aa220880080",
            "8220882a02800888a28aaa080828a",
            "8a2a02800a022a8aaa02808088a88",
            "2800a28200022282882a0a28820a8",
            "15415401154410055500154110055",
            "04154540505114044450450155440",
            "51040100511510010515054010045",
            "14410515140515150054115451440",
        },
    },
    {
        .bits = "59062f374402358a666622d29c734c1f4c",
        .bursts = {
            "0880a2a82a80a08aaa2a2222a0822",
            "2080a28820a2000aa0aa808028200",
            "8aaa0080a02a228222a02082aa2a2",
            "a280200800a8aa0028a00aa000802",
            "10401510054115115400055111001",
            "44101411554540140515411001450",
            "00150515405115054004501440444",
            "54004454050415150411500405511",
        },
    },
    {
        .bits = "7a355933c3ed4a85a574d62f81709628230f5",
        .bursts = {
            "88aa2822a828a202a0800a0020080",
            "08280a0a8a002088aaa028082000a",
            "8228aa288a08028202820a0882a0a",
            "220aa2a8aa802808288a88080a882",
            "54455040150514050504055005001",
            "11414514410554004514011514114",
            "40145111405150115550415004405",
            "01544404541145014050544050400",
        },
    },
    {
        .bits = "f736ad8fe95ada22157fd6271f7d9dcd06bfa22e",
        .bursts = {
            "a880a028028a00080a22202a2088a",
            "a8a2a02028aa080a8a008a00a200a",
            "028a2802a0a2aa080aaa08822a022",
            "a28222028a2022080a2aaa88280a0",
            "55114414145515114441141441444",
            "11111545410555114100015150500",
            "11011501004044111051015540505",
            "01441054504001044150005404115",
        },
    },
    {
        .bits = "e6a48f163f9912138fdfa4ffac8bbd0923d509a6575ec98345e",
        .bursts = {
            "800aa8a00a0a2002a8a2a80aa820a",
            "a88228aaa82800002208288a8a2a0",
            "0aa0aa280022080222a80a2000828",
            "80a8a080a82a2a88800a22a20080a",
            "01101504155440001545150011141",
            "15400551150404154151441054510",
            "55051145110554010450051505550",
            "14151000011450045010440444110",
        },
    },
    {
        .bits = "cb84615750871d13a9c9092cc220d228ec04ee33ee223fe4a5c2c8ec58572",
        .bursts = {
            "808a0a002a220082202a82a202008",
            "0aa2a888a2820200a0080a828a280",
            "0a828828820880020a8208aaa8a80",
            "a2208aa282028288800228a2aa28a",
            "50010545100545001000044551005",
            "14400554550005045055401550155",
            "10011100110105004401401144500",
            "50511141044410145005005440155",
        },
    },
};
static const HexVector TCH_AHS_VECTORS[GSM_AMR_HS_MODES] = {
    {
        .bits = "b454ccb69bbad01a6631e302",
        .bursts = {
            "088282a02028aa80aa8280000a808",
            "888008828080a202a0a808aa00028",
            "04544015140405045540450015540",
            "14454411045041150511100514550",
        },
    },
    {
        .bits = "33d1081083326b21e4b04cfd44",
        .bursts = {
            "28a2a20a228a80080a2a00a80a080",
            "0a8a882a282a2008aa020882888aa",
            "14040511104551150014050104511",
            "44001001541400041141141051004",
        },
    },
    {
        .bits = "9c585f9510312ec5895720c9c8606c",
        .bursts = {
            "88a028aa2a00a008aaa200aa22a00",
            "20280820008a828a2a02220a80222",
            "11501540045404104045400401100",
            "50401155400401154010454454500",
        },
    },
    {
        .bits = "d9db551c2931c3c100895dc6659995aca8",
        .bursts = {
            "a0080a82aa228202a800282a820a0",
            "a0000880888082088aa02a2a0888a",
            "15044010401551144104011005015",
            "55000110055000000411444154551",
        },
    },
    {
        .bits = "5590ff71d596b4f32247d21b2454d64419f06",
        .bursts = {
            "88a0888aa08002082a888aa0a2822",
            "aa808222a800080a00a28288008a8",
            "51011415045044145441005104040",
            "40110411145041141104051000404",
        },
    },
    {
        .bits = "bac6e8fa26269816771d5c00c9dfd51eb9389572",
        .bursts = {
            "82a2a2a8a2aaa28080228888a0080",
            "2aaaa08a80820a0a8808a80a88a80",
            "44110010155511041151450540450",
            "41444115550514054400055400044",
        },
    },
};
/* libosmocoding decodes these bursts as SID_UPDATE frames with these bits. */
static const HexVector TCH_AFS_SID_UPDATE_VECTOR = {
    .bits = "5f83239e6",
    .bursts = {
        "44be6864b8cb140478edee76c76c5",
        "30cb1e9979979394efccfe6346186",
        "77bd09d9953a7b8bcc92c318396b1",
        "0d98d12e3aef2e169b5d3d3b533f9",
        "00000000000000000000000000000",
        "00000000000000000000000000000",
        "00000000000000000000000000000",
        "00000000000000000000000000000",
    },
};
static const HexVector TCH_AHS_SID_UPDATE_VECTOR = {
    .bits = "da3987268",
    .bursts = {
        "866d2765bd6d7611cd5383d639270",
        "98a18a490b17c31d29d24c924f1dc",
        "49cc3e03bac6fc86da666261661f2",
        "511a5387932ec0184fa42d249ba70",
    },
};
/* Computed from the rules of 45.003 3.9.5, 3.10.8 and 3.10.9 with the mode indication 2 and the mode command 3. */
static const HexVector TCH_AFS_RATSCCH_VECTOR = {
    .bits = "b4792dc36",
    .bursts = {
        "822a28a22002200a2808008200222", "22a208a88aa0aa02a222a8228a8aa",
        "8aa0a08a2288a880288a8208a0828", "20882282aa20a80a80a8a88288aaa",
        "10115010414401054400114541401", "15455100505504054144144511110",
        "50505444045451001115051444504", "44041154410010144110444505440",
    },
};
static const HexVector TCH_AHS_RATSCCH_MARKER_VECTOR = {
    .bursts = {
        "2a002a8022a88202a802a82aaa088", "0280282282200a8a800a80a820080",
        "05540104001514041550140145510", "41041540540101015100100541504",
    },
};
static const HexVector TCH_AHS_RATSCCH_DATA_VECTOR = {
    .bits = "b4792dc36",
    .bursts = {
        "222a0a88a2208288a20028aa2a0a2", "8220200a0020aa028222a88a88280",
        "11541404551401145111045515151", "51505114445455115155045555544",
    },
};

static void parse_bits(const char *text, uint8_t *bits) {
    for (size_t i = 0; text[i] != '\0'; i++)
        bits[i] = text[i] == '1';
}

static void assert_tch_bursts(
    const uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    const char *const bursts[GSM_TCH_BLOCK_BURSTS]
) {
    for (size_t burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++) {
        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++)
            g_assert_cmpuint(data[burst][bit], ==, bursts[burst][bit] == '1');
    }
}

/* The half of the bits that belongs to other blocks is set to ones, the wrong value for most of the zeros in it. */
static void tch_vector_soft_bits(
    const char *const bursts[GSM_TCH_BLOCK_BURSTS],
    uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    for (size_t burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++) {
        size_t own_parity = burst < GSM_TCH_BLOCK_BURSTS / 2 ? 0 : 1;

        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++) {
            size_t position = bit < STEALING_FLAG_BIT ? bit : bit - STEALING_FLAG_BITS;
            bool is_flag = bit == STEALING_FLAG_BIT || bit == STEALING_FLAG_BIT + 1;
            bool is_own = is_flag ? bit == STEALING_FLAG_BIT + 1 - own_parity : position % 2 == own_parity;

            soft_bits[burst][bit] = !is_own || bursts[burst][bit] == '1' ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
        }
    }
}

static void test_tch_encode(void) {
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };
    uint8_t speech[GSM_FR_SPEECH_BITS];

    parse_bits(TCH_FR_VECTOR.speech, speech);
    gsm_tch_fr_encode(speech, data);
    assert_tch_bursts(data, TCH_FR_VECTOR.bursts);

    parse_bits(TCH_EFR_VECTOR.speech, speech);
    gsm_tch_efr_encode(speech, data);
    assert_tch_bursts(data, TCH_EFR_VECTOR.bursts);

    gsm_facch_encode(FACCH_VECTOR_BLOCK, data);
    assert_tch_bursts(data, FACCH_VECTOR_BURSTS);
}

static void test_tch_decode(void) {
    uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    uint8_t expected[GSM_FR_SPEECH_BITS];
    uint8_t speech[GSM_FR_SPEECH_BITS];
    uint8_t block[GSM_XCCH_BLOCK_BYTES];

    tch_vector_soft_bits(TCH_FR_VECTOR.bursts, soft_bits);
    parse_bits(TCH_FR_VECTOR.speech, expected);
    g_assert_false(gsm_tch_is_stolen(soft_bits));
    g_assert_true(gsm_tch_fr_decode(soft_bits, speech));
    g_assert_cmpmem(speech, GSM_FR_SPEECH_BITS, expected, GSM_FR_SPEECH_BITS);

    tch_vector_soft_bits(TCH_EFR_VECTOR.bursts, soft_bits);
    parse_bits(TCH_EFR_VECTOR.speech, expected);
    g_assert_false(gsm_tch_is_stolen(soft_bits));
    g_assert_true(gsm_tch_efr_decode(soft_bits, speech));
    g_assert_cmpmem(speech, GSM_EFR_SPEECH_BITS, expected, GSM_EFR_SPEECH_BITS);

    tch_vector_soft_bits(FACCH_VECTOR_BURSTS, soft_bits);
    g_assert_true(gsm_tch_is_stolen(soft_bits));
    g_assert_true(gsm_facch_decode(soft_bits, block));
    g_assert_cmpmem(block, sizeof(block), FACCH_VECTOR_BLOCK, sizeof(FACCH_VECTOR_BLOCK));
}

/* A full rate frame passes the parity of 3 bits as an enhanced one, but not the parity of 8 bits in the speech. */
static void test_tch_efr_decode_rejects_parity_error(void) {
    uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    uint8_t speech[GSM_EFR_SPEECH_BITS];

    tch_vector_soft_bits(TCH_FR_VECTOR.bursts, soft_bits);
    g_assert_false(gsm_tch_efr_decode(soft_bits, speech));
}

static void parse_hex(const char *text, size_t count, uint8_t *bits) {
    for (size_t i = 0; i < count; i++)
        bits[i] = (g_ascii_xdigit_value(text[i / 4]) >> (3 - i % 4)) & 1;
}

static void assert_bits(const uint8_t *bits, const char *text, size_t count) {
    g_autofree uint8_t *expected = g_new(uint8_t, count);

    parse_hex(text, count, expected);
    g_assert_cmpmem(bits, count, expected, count);
}

static void assert_bursts(const uint8_t data[][GSM_BURST_DATA_BITS], const HexVector *vector, size_t count) {
    for (size_t burst = 0; burst < count; burst++)
        assert_bits(data[burst], vector->bursts[burst], GSM_BURST_DATA_BITS);
}

static void bits_to_soft_bits(uint8_t data[][GSM_BURST_DATA_BITS], size_t count) {
    for (size_t burst = 0; burst < count; burst++) {
        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++)
            data[burst][bit] = data[burst][bit] ? GSM_SOFT_BIT_ONE : GSM_SOFT_BIT_ZERO;
    }
}

static void parse_soft_bits(const HexVector *vector, size_t count, uint8_t soft_bits[][GSM_BURST_DATA_BITS]) {
    for (size_t burst = 0; burst < count; burst++)
        parse_hex(vector->bursts[burst], GSM_BURST_DATA_BITS, soft_bits[burst]);
    bits_to_soft_bits(soft_bits, count);
}

static void test_tch_hs(void) {
    for (size_t v = 0; v < ARRAY_SIZE(TCH_HS_VECTORS); v++) {
        const HexVector *vector = &TCH_HS_VECTORS[v];
        uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };
        uint8_t speech[GSM_HR_SPEECH_BITS];

        parse_hex(vector->bits, GSM_HR_SPEECH_BITS, speech);
        gsm_tch_hs_encode(speech, data);
        assert_bursts(data, vector, GSM_TCH_HS_BLOCK_BURSTS);

        parse_soft_bits(vector, GSM_TCH_HS_BLOCK_BURSTS, data);
        g_assert_false(gsm_tch_hs_is_stolen(data));
        g_assert_true(gsm_tch_hs_decode(data, speech));
        assert_bits(speech, vector->bits, GSM_HR_SPEECH_BITS);
    }
}

static void test_facch_hs(void) {
    uint8_t data[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };
    uint8_t expected[GSM_XCCH_BLOCK_BYTES];
    uint8_t block[GSM_XCCH_BLOCK_BYTES];

    for (size_t i = 0; i < GSM_XCCH_BLOCK_BYTES; i++) {
        const char *digits = &FACCH_HS_VECTOR.bits[i * 2];

        expected[i] = (g_ascii_xdigit_value(digits[0]) << 4) | g_ascii_xdigit_value(digits[1]);
    }
    gsm_facch_hs_encode(expected, data);
    assert_bursts(data, &FACCH_HS_VECTOR, GSM_FACCH_HS_BLOCK_BURSTS);

    parse_soft_bits(&FACCH_HS_VECTOR, GSM_FACCH_HS_BLOCK_BURSTS, data);
    g_assert_true(gsm_facch_hs_is_present(data));
    g_assert_true(gsm_facch_hs_decode(data, block));
    g_assert_cmpmem(block, sizeof(block), expected, sizeof(expected));

    parse_soft_bits(&TCH_HS_VECTORS[0], GSM_TCH_HS_BLOCK_BURSTS, data);
    g_assert_false(gsm_facch_hs_is_present(data));
}

/* The data block must survive the loss of the bits that a FACCH takes in the middle of it. */
static void test_tch_data(void) {
    static const size_t bits_counts[] = { GSM_TCH_F96_DATA_BITS, GSM_TCH_F144_DATA_BITS };

    for (size_t v = 0; v < ARRAY_SIZE(TCH_DATA_VECTORS); v++) {
        const HexVector *vector = &TCH_DATA_VECTORS[v];
        uint8_t data[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };
        uint8_t bits[GSM_TCH_F144_DATA_BITS];

        parse_hex(vector->bits, bits_counts[v], bits);
        gsm_tch_data_encode(bits, bits_counts[v], data);
        assert_bursts(data, vector, GSM_TCH_DATA_BLOCK_BURSTS);

        gsm_facch_encode(FACCH_VECTOR_BLOCK, data + 7);
        bits_to_soft_bits(data, GSM_TCH_DATA_BLOCK_BURSTS);
        gsm_tch_data_decode(data, bits_counts[v], bits);
        assert_bits(bits, vector->bits, bits_counts[v]);
    }
}

static GSMAmrFrame get_vector_frame(uint8_t mode, const char *bits) {
    GSMAmrFrame frame = {
        .type = GSM_AMR_SPEECH, .mode = mode, .mode_indication = mode % 4, .mode_command = mode / 2,
    };

    parse_hex(bits, gsm_amr_get_mode_bits(mode), frame.bits);
    return frame;
}

static void test_tch_afs_speech(void) {
    for (uint8_t mode = 0; mode < GSM_AMR_MODES; mode++) {
        const HexVector *vector = &TCH_AFS_VECTORS[mode];
        const uint8_t modes[GSM_AMR_SET_MODES] = { mode, mode, mode, mode };
        GSMAmrFrame frame = get_vector_frame(mode, vector->bits);
        GSMAmrFrame received = { 0 };
        uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };

        gsm_tch_afs_encode(&frame, data);
        assert_bursts(data, vector, GSM_TCH_BLOCK_BURSTS);

        parse_soft_bits(vector, GSM_TCH_BLOCK_BURSTS, data);
        g_assert_true(gsm_tch_afs_decode(data, modes, &received));
        g_assert_cmpint(received.type, ==, GSM_AMR_SPEECH);
        g_assert_cmpuint(received.mode_command, ==, mode / 2);
        assert_bits(received.bits, vector->bits, gsm_amr_get_mode_bits(mode));
    }
}

static void test_tch_ahs_speech(void) {
    for (uint8_t mode = 0; mode < GSM_AMR_HS_MODES; mode++) {
        const HexVector *vector = &TCH_AHS_VECTORS[mode];
        const uint8_t modes[GSM_AMR_SET_MODES] = { mode, mode, mode, mode };
        GSMAmrFrame frame = get_vector_frame(mode, vector->bits);
        GSMAmrFrame received = { 0 };
        uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };

        gsm_tch_ahs_encode(&frame, data);
        assert_bursts(data, vector, GSM_TCH_HS_BLOCK_BURSTS);

        parse_soft_bits(vector, GSM_TCH_HS_BLOCK_BURSTS, data);
        g_assert_true(gsm_tch_ahs_decode(data, modes, &received));
        g_assert_cmpint(received.type, ==, GSM_AMR_SPEECH);
        g_assert_cmpuint(received.mode_command, ==, mode / 2);
        assert_bits(received.bits, vector->bits, gsm_amr_get_mode_bits(mode));
    }
}

static const uint8_t AMR_MODES[GSM_AMR_SET_MODES] = { 0, 2, 4, 5 };

static void test_amr_sid_update(void) {
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    GSMAmrFrame received = { 0 };

    parse_soft_bits(&TCH_AFS_SID_UPDATE_VECTOR, GSM_TCH_BLOCK_BURSTS, data);
    g_assert_true(gsm_tch_afs_decode(data, AMR_MODES, &received));
    g_assert_cmpint(received.type, ==, GSM_AMR_SID_UPDATE);
    g_assert_cmpuint(received.mode_indication, ==, 2);
    g_assert_cmpuint(received.mode_command, ==, 1);
    assert_bits(received.bits, TCH_AFS_SID_UPDATE_VECTOR.bits, GSM_AMR_MESSAGE_BITS);

    received = (GSMAmrFrame) { 0 };
    parse_soft_bits(&TCH_AHS_SID_UPDATE_VECTOR, GSM_TCH_HS_BLOCK_BURSTS, data);
    g_assert_true(gsm_tch_ahs_decode(data, AMR_MODES, &received));
    g_assert_cmpint(received.type, ==, GSM_AMR_SID_UPDATE);
    g_assert_cmpuint(received.mode_indication, ==, 2);
    g_assert_cmpuint(received.mode_command, ==, 1);
    assert_bits(received.bits, TCH_AHS_SID_UPDATE_VECTOR.bits, GSM_AMR_MESSAGE_BITS);
}

/* The half rate channel sends the message in the frame after the marker, only the order tells it from speech. */
static void test_amr_ratscch(void) {
    GSMAmrFrame message = { .type = GSM_AMR_RATSCCH, .mode_indication = 2, .mode_command = 3 };
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };
    GSMAmrFrame received = { 0 };

    parse_hex(TCH_AFS_RATSCCH_VECTOR.bits, GSM_AMR_MESSAGE_BITS, message.bits);
    gsm_tch_afs_encode(&message, data);
    assert_bursts(data, &TCH_AFS_RATSCCH_VECTOR, GSM_TCH_BLOCK_BURSTS);
    bits_to_soft_bits(data, GSM_TCH_BLOCK_BURSTS);
    g_assert_true(gsm_tch_afs_decode(data, AMR_MODES, &received));
    g_assert_cmpint(received.type, ==, GSM_AMR_RATSCCH);
    g_assert_cmpuint(received.mode_indication, ==, 2);
    g_assert_cmpuint(received.mode_command, ==, 3);
    assert_bits(received.bits, TCH_AFS_RATSCCH_VECTOR.bits, GSM_AMR_MESSAGE_BITS);

    memset(data, 0, sizeof(data));
    received = (GSMAmrFrame) { 0 };
    gsm_tch_ahs_encode(&message, data);
    assert_bursts(data, &TCH_AHS_RATSCCH_MARKER_VECTOR, GSM_TCH_HS_BLOCK_BURSTS);
    bits_to_soft_bits(data, GSM_TCH_HS_BLOCK_BURSTS);
    g_assert_true(gsm_tch_ahs_decode(data, AMR_MODES, &received));
    g_assert_cmpint(received.type, ==, GSM_AMR_RATSCCH);

    memset(data, 0, sizeof(data));
    message.type = GSM_AMR_RATSCCH_DATA;
    gsm_tch_ahs_encode(&message, data);
    assert_bursts(data, &TCH_AHS_RATSCCH_DATA_VECTOR, GSM_TCH_HS_BLOCK_BURSTS);
    bits_to_soft_bits(data, GSM_TCH_HS_BLOCK_BURSTS);
    g_assert_true(gsm_tch_ahs_decode(data, AMR_MODES, &received));
    g_assert_cmpint(received.type, ==, GSM_AMR_RATSCCH_DATA);
    g_assert_cmpuint(received.mode_command, ==, 3);
    assert_bits(received.bits, TCH_AHS_RATSCCH_DATA_VECTOR.bits, GSM_AMR_MESSAGE_BITS);
}

/* A speech frame starts in the bursts of the end of a SID frame, which it cancels. */
static void test_amr_sid_inhibition(void) {
    static const GSMAmrFrameType inhibitions[][2] = {
        { GSM_AMR_SID_FIRST, GSM_AMR_SID_FIRST_INHIBIT },
        { GSM_AMR_SID_UPDATE, GSM_AMR_SID_UPDATE_INHIBIT },
    };

    for (size_t i = 0; i < ARRAY_SIZE(inhibitions); i++) {
        uint8_t data[GSM_TCH_HS_HALF_BURSTS + GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };
        GSMAmrFrame speech = get_vector_frame(4, TCH_AHS_VECTORS[4].bits);
        GSMAmrFrame sid = { .type = inhibitions[i][0], .is_indication = true, .mode_indication = 3 };
        GSMAmrFrame received = { .is_indication = true };

        gsm_tch_ahs_encode(&sid, data);
        sid.type = inhibitions[i][1];
        gsm_tch_ahs_encode(&sid, data + GSM_TCH_HS_HALF_BURSTS);
        speech.mode_indication = 2;
        gsm_tch_ahs_encode(&speech, data + GSM_TCH_HS_HALF_BURSTS);
        bits_to_soft_bits(data, ARRAY_SIZE(data));

        g_assert_true(gsm_tch_ahs_decode(data, AMR_MODES, &received));
        g_assert_cmpint(received.type, ==, inhibitions[i][1]);
        g_assert_cmpuint(received.mode_indication, ==, 3);
    }
}

/* The frame after ONSET has only the mode command, so its codec mode is known only from ONSET. */
static void test_amr_onset(void) {
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };
    GSMAmrFrame speech = get_vector_frame(4, TCH_AFS_VECTORS[4].bits);
    GSMAmrFrame onset = { .type = GSM_AMR_ONSET, .mode_indication = 2 };
    GSMAmrFrame received = { 0 };

    gsm_tch_afs_encode(&onset, data);
    gsm_tch_afs_encode(&speech, data);
    bits_to_soft_bits(data, GSM_TCH_BLOCK_BURSTS);
    g_assert_true(gsm_tch_afs_decode(data, AMR_MODES, &received));
    g_assert_cmpuint(received.mode, ==, 4);

    memset(data, 0, sizeof(data));
    received = (GSMAmrFrame) { 0 };
    gsm_tch_ahs_encode(&onset, data);
    gsm_tch_ahs_encode(&speech, data);
    bits_to_soft_bits(data, GSM_TCH_HS_BLOCK_BURSTS);
    g_assert_true(gsm_tch_ahs_decode(data, AMR_MODES, &received));
    g_assert_cmpuint(received.mode, ==, 4);
}

static void test_amr_rejects_parity_error(void) {
    static const uint8_t wrong_modes[GSM_AMR_SET_MODES] = { 3, 3, 3, 3 };
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    GSMAmrFrame received = { 0 };

    parse_soft_bits(&TCH_AFS_VECTORS[4], GSM_TCH_BLOCK_BURSTS, data);
    g_assert_false(gsm_tch_afs_decode(data, wrong_modes, &received));
    parse_soft_bits(&TCH_AHS_VECTORS[4], GSM_TCH_HS_BLOCK_BURSTS, data);
    g_assert_false(gsm_tch_ahs_decode(data, wrong_modes, &received));
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/gsm-tch/encode", test_tch_encode);
    g_test_add_func("/gsm-tch/decode", test_tch_decode);
    g_test_add_func("/gsm-tch/efr-decode-rejects-parity-error", test_tch_efr_decode_rejects_parity_error);
    g_test_add_func("/gsm-tch/half-rate", test_tch_hs);
    g_test_add_func("/gsm-tch/half-rate-facch", test_facch_hs);
    g_test_add_func("/gsm-tch/data", test_tch_data);
    g_test_add_func("/gsm-tch/amr-full-rate-speech", test_tch_afs_speech);
    g_test_add_func("/gsm-tch/amr-half-rate-speech", test_tch_ahs_speech);
    g_test_add_func("/gsm-tch/amr-sid-update", test_amr_sid_update);
    g_test_add_func("/gsm-tch/amr-ratscch", test_amr_ratscch);
    g_test_add_func("/gsm-tch/amr-sid-inhibition", test_amr_sid_inhibition);
    g_test_add_func("/gsm-tch/amr-onset", test_amr_onset);
    g_test_add_func("/gsm-tch/amr-rejects-parity-error", test_amr_rejects_parity_error);
    return g_test_run();
}
