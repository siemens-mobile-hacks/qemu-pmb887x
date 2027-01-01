/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-amr.h"

#include "gsm-coding-internal.h"

#define GSM_AMR_PARITY_BITS 6
#define GSM_AMR_POLYNOMIAL 0x2F
/* The longest code word, of TCH/AFS10.2. */
#define GSM_AMR_CODE_WORD_BITS_MAX (3 * (204 + GSM_AMR_PARITY_BITS + 4))

#define GSM_AFS_IN_BAND_BITS 8
#define GSM_AHS_IN_BAND_BITS 4
#define GSM_AMR_SID_IN_BAND_BITS 16

/* A half block of the frames without speech: the in-band data, then the message or the marker of the frame type. */
#define GSM_AMR_HALF_BITS (GSM_XCCH_CODED_BITS / 2)
#define GSM_AMR_FIELD_BITS (GSM_AMR_HALF_BITS - GSM_AMR_SID_IN_BAND_BITS)
#define GSM_AMR_MESSAGE_PARITY_BITS 14
#define GSM_AMR_MESSAGE_POLYNOMIAL 0x202D
#define GSM_AMR_MESSAGE_UNCODED_BITS (GSM_AMR_MESSAGE_BITS + GSM_AMR_MESSAGE_PARITY_BITS)

typedef struct GSMAmrCoding GSMAmrCoding;

/* How the bits of a speech frame are coded. The bits after class 1 are sent as they are. */
struct GSMAmrCoding {
    const GSMConvCode *code;
    uint8_t protected_bits;
    uint8_t class_1_bits;
    uint8_t punctured_count;
    const uint16_t *punctured;
};

/* 45.003 tables 7 to 14: which bit s(n + 1) of a speech frame each bit d(k) is. */
static const uint8_t GSM_AMR_4_75_BIT_ORDER[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 23, 24, 25, 26, 27, 28, 48, 49, 61, 62, 82, 83, 47, 46, 45,
    44, 81, 80, 79, 78, 17, 18, 20, 22, 77, 76, 75, 74, 29, 30, 43, 42, 41, 40, 38, 39, 16, 19, 21, 50, 51, 59, 60, 63,
    64, 72, 73, 84, 85, 93, 94, 32, 33, 35, 36, 53, 54, 56, 57, 66, 67, 69, 70, 87, 88, 90, 91, 34, 55, 68, 89, 37, 58,
    71, 92, 31, 52, 65, 86,
};
static const uint8_t GSM_AMR_5_15_BIT_ORDER[] = {
    7, 6, 5, 4, 3, 2, 1, 0, 15, 14, 13, 12, 11, 10, 9, 8, 23, 24, 25, 26, 27, 46, 65, 84, 45, 44, 43, 64, 63, 62, 83,
    82, 81, 102, 101, 100, 42, 61, 80, 99, 28, 47, 66, 85, 18, 41, 60, 79, 98, 29, 48, 67, 17, 20, 22, 40, 59, 78, 97,
    21, 30, 49, 68, 86, 19, 16, 87, 39, 38, 58, 57, 77, 35, 54, 73, 92, 76, 96, 95, 36, 55, 74, 93, 32, 51, 33, 52, 70,
    71, 89, 90, 31, 50, 69, 88, 37, 56, 75, 94, 34, 53, 72, 91,
};
static const uint8_t GSM_AMR_5_9_BIT_ORDER[] = {
    0, 1, 4, 5, 3, 6, 7, 2, 13, 15, 8, 9, 11, 12, 14, 10, 16, 28, 74, 29, 75, 27, 73, 26, 72, 30, 76, 51, 97, 50, 71,
    96, 117, 31, 77, 52, 98, 49, 70, 95, 116, 53, 99, 32, 78, 33, 79, 48, 69, 94, 115, 47, 68, 93, 114, 46, 67, 92, 113,
    19, 21, 23, 22, 18, 17, 20, 24, 111, 43, 89, 110, 64, 65, 44, 90, 25, 45, 66, 91, 112, 54, 100, 40, 61, 86, 107, 39,
    60, 85, 106, 36, 57, 82, 103, 35, 56, 81, 102, 34, 55, 80, 101, 42, 63, 88, 109, 41, 62, 87, 108, 38, 59, 84, 105,
    37, 58, 83, 104,
};
static const uint8_t GSM_AMR_6_7_BIT_ORDER[] = {
    0, 1, 4, 3, 5, 6, 13, 7, 2, 8, 9, 11, 15, 12, 14, 10, 28, 82, 29, 83, 27, 81, 26, 80, 30, 84, 16, 55, 109, 56, 110,
    31, 85, 57, 111, 48, 73, 102, 127, 32, 86, 51, 76, 105, 130, 52, 77, 106, 131, 58, 112, 33, 87, 19, 23, 53, 78, 107,
    132, 21, 22, 18, 17, 20, 24, 25, 50, 75, 104, 129, 47, 72, 101, 126, 54, 79, 108, 133, 46, 71, 100, 125, 128, 103,
    74, 49, 45, 70, 99, 124, 42, 67, 96, 121, 39, 64, 93, 118, 38, 63, 92, 117, 35, 60, 89, 114, 34, 59, 88, 113, 44,
    69, 98, 123, 43, 68, 97, 122, 41, 66, 95, 120, 40, 65, 94, 119, 37, 62, 91, 116, 36, 61, 90, 115,
};
static const uint8_t GSM_AMR_7_4_BIT_ORDER[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 26, 87, 27, 88, 28, 89, 29, 90, 30, 91, 51, 80, 112, 141,
    52, 81, 113, 142, 54, 83, 115, 144, 55, 84, 116, 145, 58, 119, 59, 120, 21, 22, 23, 17, 18, 19, 31, 60, 92, 121, 56,
    85, 117, 146, 20, 24, 25, 50, 79, 111, 140, 57, 86, 118, 147, 49, 78, 110, 139, 48, 77, 53, 82, 114, 143, 109, 138,
    47, 76, 108, 137, 32, 33, 61, 62, 93, 94, 122, 123, 41, 42, 43, 44, 45, 46, 70, 71, 72, 73, 74, 75, 102, 103, 104,
    105, 106, 107, 131, 132, 133, 134, 135, 136, 34, 63, 95, 124, 35, 64, 96, 125, 36, 65, 97, 126, 37, 66, 98, 127, 38,
    67, 99, 128, 39, 68, 100, 129, 40, 69, 101, 130,
};
static const uint8_t GSM_AMR_7_95_BIT_ORDER[] = {
    8, 7, 6, 5, 4, 3, 2, 14, 16, 9, 10, 12, 13, 15, 11, 17, 20, 22, 24, 23, 19, 18, 21, 56, 88, 122, 154, 57, 89, 123,
    155, 58, 90, 124, 156, 52, 84, 118, 150, 53, 85, 119, 151, 27, 93, 28, 94, 29, 95, 30, 96, 31, 97, 61, 127, 62, 128,
    63, 129, 59, 91, 125, 157, 32, 98, 64, 130, 1, 0, 25, 26, 33, 99, 34, 100, 65, 131, 66, 132, 54, 86, 120, 152, 60,
    92, 126, 158, 55, 87, 121, 153, 117, 116, 115, 46, 78, 112, 144, 43, 75, 109, 141, 40, 72, 106, 138, 36, 68, 102,
    134, 114, 149, 148, 147, 146, 83, 82, 81, 80, 51, 50, 49, 48, 47, 45, 44, 42, 39, 35, 79, 77, 76, 74, 71, 67, 113,
    111, 110, 108, 105, 101, 145, 143, 142, 140, 137, 133, 41, 73, 107, 139, 37, 69, 103, 135, 38, 70, 104, 136,
};
static const uint8_t GSM_AMR_10_2_BIT_ORDER[] = {
    7, 6, 5, 4, 3, 2, 1, 0, 16, 15, 14, 13, 12, 11, 10, 9, 8, 26, 27, 28, 29, 30, 31, 115, 116, 117, 118, 119, 120, 72,
    73, 161, 162, 65, 68, 69, 108, 111, 112, 154, 157, 158, 197, 200, 201, 32, 33, 121, 122, 74, 75, 163, 164, 66, 109,
    155, 198, 19, 23, 21, 22, 18, 17, 20, 24, 25, 37, 36, 35, 34, 80, 79, 78, 77, 126, 125, 124, 123, 169, 168, 167,
    166, 70, 67, 71, 113, 110, 114, 159, 156, 160, 202, 199, 203, 76, 165, 81, 82, 92, 91, 93, 83, 95, 85, 84, 94, 101,
    102, 96, 104, 86, 103, 87, 97, 127, 128, 138, 137, 139, 129, 141, 131, 130, 140, 147, 148, 142, 150, 132, 149, 133,
    143, 170, 171, 181, 180, 182, 172, 184, 174, 173, 183, 190, 191, 185, 193, 175, 192, 176, 186, 38, 39, 49, 48, 50,
    40, 52, 42, 41, 51, 58, 59, 53, 61, 43, 60, 44, 54, 194, 179, 189, 196, 177, 195, 178, 187, 188, 151, 136, 146, 153,
    134, 152, 135, 144, 145, 105, 90, 100, 107, 88, 106, 89, 98, 99, 62, 47, 57, 64, 45, 63, 46, 55, 56,
};
static const uint8_t GSM_AMR_12_2_BIT_ORDER[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 23, 15, 16, 17, 18, 19, 20, 21, 22, 24, 25, 26, 27, 28, 38, 141,
    39, 142, 40, 143, 41, 144, 42, 145, 43, 146, 44, 147, 45, 148, 46, 149, 47, 97, 150, 200, 48, 98, 151, 201, 49, 99,
    152, 202, 86, 136, 189, 239, 87, 137, 190, 240, 88, 138, 191, 241, 91, 194, 92, 195, 93, 196, 94, 197, 95, 198, 29,
    30, 31, 32, 33, 34, 35, 50, 100, 153, 203, 89, 139, 192, 242, 51, 101, 154, 204, 55, 105, 158, 208, 90, 140, 193,
    243, 59, 109, 162, 212, 63, 113, 166, 216, 67, 117, 170, 220, 36, 37, 54, 53, 52, 58, 57, 56, 62, 61, 60, 66, 65,
    64, 70, 69, 68, 104, 103, 102, 108, 107, 106, 112, 111, 110, 116, 115, 114, 120, 119, 118, 157, 156, 155, 161, 160,
    159, 165, 164, 163, 169, 168, 167, 173, 172, 171, 207, 206, 205, 211, 210, 209, 215, 214, 213, 219, 218, 217, 223,
    222, 221, 73, 72, 71, 76, 75, 74, 79, 78, 77, 82, 81, 80, 85, 84, 83, 123, 122, 121, 126, 125, 124, 129, 128, 127,
    132, 131, 130, 135, 134, 133, 176, 175, 174, 179, 178, 177, 182, 181, 180, 185, 184, 183, 188, 187, 186, 226, 225,
    224, 229, 228, 227, 232, 231, 230, 235, 234, 233, 238, 237, 236, 96, 199,
};
/* 45.003 3.9.4.4: the bits C(k) that are not transmitted. */
static const uint16_t GSM_AFS_4_75_PUNCTURED_BITS[] = {
    0, 1, 2, 4, 5, 7, 9, 15, 25, 35, 45, 55, 65, 75, 85, 95, 105, 115, 125, 135, 145, 155, 165, 175, 185, 195, 205, 215,
    225, 235, 245, 255, 265, 275, 285, 295, 305, 315, 325, 335, 345, 355, 365, 375, 385, 395, 400, 405, 410, 415, 420,
    425, 430, 435, 440, 445, 450, 455, 459, 460, 465, 470, 475, 479, 480, 485, 490, 495, 499, 500, 505, 509, 510, 515,
    517, 519, 520, 522, 524, 525, 526, 527, 529, 530, 531, 532, 534,
};
static const uint16_t GSM_AFS_5_15_PUNCTURED_BITS[] = {
    0, 4, 5, 9, 10, 14, 15, 20, 25, 30, 35, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160, 170, 180, 190,
    200, 210, 220, 230, 240, 250, 260, 270, 280, 290, 300, 310, 315, 320, 325, 330, 334, 335, 340, 344, 345, 350, 354,
    355, 360, 364, 365, 370, 374, 375, 380, 384, 385, 390, 394, 395, 400, 404, 405, 410, 414, 415, 420, 424, 425, 430,
    434, 435, 440, 444, 445, 450, 454, 455, 460, 464, 465, 470, 474, 475, 480, 484, 485, 490, 494, 495, 500, 504, 505,
    510, 514, 515, 520, 524, 525, 529, 530, 534, 535, 539, 540, 544, 545, 549, 550, 554, 555, 559, 560, 564,
};
static const uint16_t GSM_AFS_5_9_PUNCTURED_BITS[] = {
    0, 1, 3, 5, 7, 11, 15, 31, 47, 63, 79, 95, 111, 127, 143, 159, 175, 191, 207, 223, 239, 255, 271, 287, 303, 319,
    327, 331, 335, 343, 347, 351, 359, 363, 367, 375, 379, 383, 391, 395, 399, 407, 411, 415, 423, 427, 431, 439, 443,
    447, 455, 459, 463, 467, 471, 475, 479, 483, 487, 491, 495, 499, 503, 507, 509, 511, 512, 513, 515, 516, 517, 519,
};
static const uint16_t GSM_AFS_6_7_PUNCTURED_BITS[] = {
    1, 3, 7, 11, 15, 27, 39, 55, 67, 79, 95, 107, 119, 135, 147, 159, 175, 187, 199, 215, 227, 239, 255, 267, 279, 287,
    291, 295, 299, 303, 307, 311, 315, 319, 323, 327, 331, 335, 339, 343, 347, 351, 355, 359, 363, 367, 369, 371, 375,
    377, 379, 383, 385, 387, 391, 393, 395, 399, 401, 403, 407, 409, 411, 415, 417, 419, 423, 425, 427, 431, 433, 435,
    439, 441, 443, 447, 449, 451, 455, 457, 459, 463, 465, 467, 471, 473, 475, 479, 481, 483, 487, 489, 491, 495, 497,
    499, 503, 505, 507, 511, 513, 515, 519, 521, 523, 527, 529, 531, 535, 537, 539, 543, 545, 547, 549, 551, 553, 555,
    557, 559, 561, 563, 565, 567, 569, 571, 573, 575,
};
static const uint16_t GSM_AFS_7_4_PUNCTURED_BITS[] = {
    0, 355, 361, 367, 373, 379, 385, 391, 397, 403, 409, 415, 421, 427, 433, 439, 445, 451, 457, 460, 463, 466, 468,
    469, 471, 472,
};
static const uint16_t GSM_AFS_7_95_PUNCTURED_BITS[] = {
    1, 2, 4, 5, 8, 22, 70, 118, 166, 214, 262, 310, 317, 319, 325, 332, 334, 341, 343, 349, 356, 358, 365, 367, 373,
    380, 382, 385, 389, 391, 397, 404, 406, 409, 413, 415, 421, 428, 430, 433, 437, 439, 445, 452, 454, 457, 461, 463,
    469, 476, 478, 481, 485, 487, 490, 493, 500, 502, 503, 505, 506, 508, 509, 511, 512,
};
static const uint16_t GSM_AFS_10_2_PUNCTURED_BITS[] = {
    1, 4, 7, 10, 16, 19, 22, 28, 31, 34, 40, 43, 46, 52, 55, 58, 64, 67, 70, 76, 79, 82, 88, 91, 94, 100, 103, 106, 112,
    115, 118, 124, 127, 130, 136, 139, 142, 148, 151, 154, 160, 163, 166, 172, 175, 178, 184, 187, 190, 196, 199, 202,
    208, 211, 214, 220, 223, 226, 232, 235, 238, 244, 247, 250, 256, 259, 262, 268, 271, 274, 280, 283, 286, 292, 295,
    298, 304, 307, 310, 316, 319, 322, 325, 328, 331, 334, 337, 340, 343, 346, 349, 352, 355, 358, 361, 364, 367, 370,
    373, 376, 379, 382, 385, 388, 391, 394, 397, 400, 403, 406, 409, 412, 415, 418, 421, 424, 427, 430, 433, 436, 439,
    442, 445, 448, 451, 454, 457, 460, 463, 466, 469, 472, 475, 478, 481, 484, 487, 490, 493, 496, 499, 502, 505, 508,
    511, 514, 517, 520, 523, 526, 529, 532, 535, 538, 541, 544, 547, 550, 553, 556, 559, 562, 565, 568, 571, 574, 577,
    580, 583, 586, 589, 592, 595, 598, 601, 604, 607, 609, 610, 613, 616, 619, 621, 622, 625, 627, 628, 631, 633, 634,
    636, 637, 639, 640,
};
static const uint16_t GSM_AFS_12_2_PUNCTURED_BITS[] = {
    321, 325, 329, 333, 337, 341, 345, 349, 353, 357, 361, 363, 365, 369, 373, 377, 379, 381, 385, 389, 393, 395, 397,
    401, 405, 409, 411, 413, 417, 421, 425, 427, 429, 433, 437, 441, 443, 445, 449, 453, 457, 459, 461, 465, 469, 473,
    475, 477, 481, 485, 489, 491, 493, 495, 497, 499, 501, 503, 505, 507,
};
/* 45.003 3.10.7.4. */
static const uint16_t GSM_AHS_4_75_PUNCTURED_BITS[] = {
    1, 2, 4, 5, 7, 8, 10, 13, 16, 22, 28, 34, 40, 46, 52, 58, 64, 70, 76, 82, 88, 94, 100, 106, 112, 118, 124, 130, 136,
    142, 148, 151, 154, 160, 163, 166, 172, 175, 178, 184, 187, 190, 196, 199, 202, 208, 211, 214, 220, 223, 226, 232,
    235, 238, 241, 244, 247, 250, 253, 256, 259, 262, 265, 268, 271, 274, 275, 277, 278, 280, 281, 283, 284,
};
static const uint16_t GSM_AHS_5_15_PUNCTURED_BITS[] = {
    0, 1, 3, 4, 6, 9, 12, 15, 18, 21, 27, 33, 39, 45, 51, 54, 57, 63, 69, 75, 81, 87, 90, 93, 99, 105, 111, 117, 123,
    126, 129, 135, 141, 147, 153, 159, 162, 165, 168, 171, 174, 177, 180, 183, 186, 189, 192, 195, 198, 201, 204, 207,
    210, 213, 216, 219, 222, 225, 228, 231, 234, 237, 240, 243, 244, 246, 249, 252, 255, 256, 258, 261, 264, 267, 268,
    270, 273, 276, 279, 280, 282, 285, 288, 289, 291, 294, 295, 297, 298, 300, 301,
};
static const uint16_t GSM_AHS_5_9_PUNCTURED_BITS[] = {
    1, 15, 71, 127, 139, 151, 163, 175, 187, 195, 203, 211, 215, 219, 221, 223,
};
static const uint16_t GSM_AHS_6_7_PUNCTURED_BITS[] = {
    1, 3, 9, 19, 29, 39, 49, 59, 69, 79, 89, 99, 109, 119, 129, 139, 149, 159, 167, 169, 177, 179, 187, 189, 197, 199,
    203, 207, 209, 213, 217, 219, 223, 227, 229, 231, 233, 235, 237, 239,
};
static const uint16_t GSM_AHS_7_4_PUNCTURED_BITS[] = {
    1, 3, 7, 11, 19, 23, 27, 35, 39, 43, 51, 55, 59, 67, 71, 75, 83, 87, 91, 99, 103, 107, 115, 119, 123, 131, 135, 139,
    143, 147, 151, 155, 159, 163, 167, 171, 175, 179, 183, 187, 191, 195, 199, 203, 207, 211, 215, 219, 221, 223, 227,
    229, 231, 235, 237, 239, 243, 245, 247, 251, 253, 255, 257, 259,
};
static const uint16_t GSM_AHS_7_95_PUNCTURED_BITS[] = {
    1, 3, 5, 7, 11, 15, 19, 23, 27, 31, 35, 43, 47, 51, 55, 59, 63, 67, 71, 79, 83, 87, 91, 95, 99, 103, 107, 115, 119,
    123, 127, 131, 135, 139, 143, 151, 155, 159, 163, 167, 171, 175, 177, 179, 183, 185, 187, 191, 193, 195, 197, 199,
    203, 205, 207, 211, 213, 215, 219, 221, 223, 227, 229, 231, 233, 235, 239, 241, 243, 247, 249, 251, 255, 257, 259,
    261, 263, 265,
};
static const uint8_t *const GSM_AMR_BIT_ORDERS[GSM_AMR_MODES] = {
    GSM_AMR_4_75_BIT_ORDER, GSM_AMR_5_15_BIT_ORDER, GSM_AMR_5_9_BIT_ORDER, GSM_AMR_6_7_BIT_ORDER,
    GSM_AMR_7_4_BIT_ORDER, GSM_AMR_7_95_BIT_ORDER, GSM_AMR_10_2_BIT_ORDER, GSM_AMR_12_2_BIT_ORDER,
};
static const uint8_t GSM_AMR_MODE_BITS[GSM_AMR_MODES] = {
    ARRAY_SIZE(GSM_AMR_4_75_BIT_ORDER), ARRAY_SIZE(GSM_AMR_5_15_BIT_ORDER), ARRAY_SIZE(GSM_AMR_5_9_BIT_ORDER),
    ARRAY_SIZE(GSM_AMR_6_7_BIT_ORDER), ARRAY_SIZE(GSM_AMR_7_4_BIT_ORDER), ARRAY_SIZE(GSM_AMR_7_95_BIT_ORDER),
    ARRAY_SIZE(GSM_AMR_10_2_BIT_ORDER), ARRAY_SIZE(GSM_AMR_12_2_BIT_ORDER),
};

/* 45.003 3.9.4.4 and 3.10.7.4: the names tell the rate and the polynomial of the feedback. */
static const GSMConvCode GSM_CONV_AMR_HALF = {
    .memory = 4, .outputs_count = 2, .feedback = 0x19, .polynomials = { 0x19, 0x1B },
};
static const GSMConvCode GSM_CONV_AMR_THIRD_G3 = {
    .memory = 4, .outputs_count = 3, .feedback = 0x1F, .polynomials = { 0x1B, 0x15, 0x1F },
};
static const GSMConvCode GSM_CONV_AMR_THIRD_G4 = {
    .memory = 6, .outputs_count = 3, .feedback = 0x6D, .polynomials = { 0x6D, 0x53, 0x5F },
};
static const GSMConvCode GSM_CONV_AMR_QUARTER_G3 = {
    .memory = 4, .outputs_count = 4, .feedback = 0x1F, .polynomials = { 0x1B, 0x15, 0x1F, 0x1F },
};
static const GSMConvCode GSM_CONV_AMR_QUARTER_G6 = {
    .memory = 6, .outputs_count = 4, .feedback = 0x5F, .polynomials = { 0x6D, 0x53, 0x5F, 0x5F },
};
static const GSMConvCode GSM_CONV_AMR_FIFTH_G3 = {
    .memory = 4, .outputs_count = 5, .feedback = 0x1F, .polynomials = { 0x1B, 0x1B, 0x15, 0x1F, 0x1F },
};
static const GSMConvCode GSM_CONV_AMR_FIFTH_G6 = {
    .memory = 6, .outputs_count = 5, .feedback = 0x5F, .polynomials = { 0x6D, 0x6D, 0x53, 0x5F, 0x5F },
};

/* 45.003 3.9.4.2, 3.9.4.3 and 3.9.4.4. */
static const GSMAmrCoding GSM_AFS_CODINGS[GSM_AMR_MODES] = {
    {
        .code = &GSM_CONV_AMR_FIFTH_G6, .protected_bits = 39, .class_1_bits = ARRAY_SIZE(GSM_AMR_4_75_BIT_ORDER),
        .punctured = GSM_AFS_4_75_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AFS_4_75_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_FIFTH_G3, .protected_bits = 49, .class_1_bits = ARRAY_SIZE(GSM_AMR_5_15_BIT_ORDER),
        .punctured = GSM_AFS_5_15_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AFS_5_15_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_QUARTER_G6, .protected_bits = 55, .class_1_bits = ARRAY_SIZE(GSM_AMR_5_9_BIT_ORDER),
        .punctured = GSM_AFS_5_9_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AFS_5_9_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_QUARTER_G3, .protected_bits = 55, .class_1_bits = ARRAY_SIZE(GSM_AMR_6_7_BIT_ORDER),
        .punctured = GSM_AFS_6_7_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AFS_6_7_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_THIRD_G3, .protected_bits = 61, .class_1_bits = ARRAY_SIZE(GSM_AMR_7_4_BIT_ORDER),
        .punctured = GSM_AFS_7_4_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AFS_7_4_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_THIRD_G4, .protected_bits = 75, .class_1_bits = ARRAY_SIZE(GSM_AMR_7_95_BIT_ORDER),
        .punctured = GSM_AFS_7_95_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AFS_7_95_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_THIRD_G3, .protected_bits = 65, .class_1_bits = ARRAY_SIZE(GSM_AMR_10_2_BIT_ORDER),
        .punctured = GSM_AFS_10_2_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AFS_10_2_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_HALF, .protected_bits = 81, .class_1_bits = ARRAY_SIZE(GSM_AMR_12_2_BIT_ORDER),
        .punctured = GSM_AFS_12_2_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AFS_12_2_PUNCTURED_BITS),
    },
};
/* 45.003 3.10.7.2, 3.10.7.3 and 3.10.7.4. */
static const GSMAmrCoding GSM_AHS_CODINGS[GSM_AMR_HS_MODES] = {
    {
        .code = &GSM_CONV_AMR_THIRD_G4, .protected_bits = 39, .class_1_bits = 83,
        .punctured = GSM_AHS_4_75_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AHS_4_75_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_THIRD_G3, .protected_bits = 49, .class_1_bits = 91,
        .punctured = GSM_AHS_5_15_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AHS_5_15_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_HALF, .protected_bits = 55, .class_1_bits = 102,
        .punctured = GSM_AHS_5_9_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AHS_5_9_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_HALF, .protected_bits = 55, .class_1_bits = 110,
        .punctured = GSM_AHS_6_7_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AHS_6_7_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_HALF, .protected_bits = 61, .class_1_bits = 120,
        .punctured = GSM_AHS_7_4_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AHS_7_4_PUNCTURED_BITS),
    },
    {
        .code = &GSM_CONV_AMR_HALF, .protected_bits = 67, .class_1_bits = 123,
        .punctured = GSM_AHS_7_95_PUNCTURED_BITS, .punctured_count = ARRAY_SIZE(GSM_AHS_7_95_PUNCTURED_BITS),
    },
};

/* 45.003 3.9 and 3.10: the coded in-band data, ic(0) in the least significant bit. */
static const uint16_t GSM_AFS_IN_BAND_CODES[GSM_AMR_SET_MODES] = { 0x00, 0xBA, 0x5D, 0xE7 };
static const uint16_t GSM_AHS_IN_BAND_CODES[GSM_AMR_SET_MODES] = { 0x0, 0x9, 0x7, 0xE };
static const uint16_t GSM_AMR_SID_IN_BAND_CODES[GSM_AMR_SET_MODES] = { 0x530F, 0x3EB8, 0x8863, 0xE5D4 };

/* 45.003 3.9.1.3, 3.9.5.3, 3.10.1.3 and 3.10.8.2: the sequences that the identification markers repeat. */
static const char GSM_AMR_SID_MARKER[] = "010011110";
static const char GSM_AMR_INVERTED_SID_MARKER[] = "101100001";
static const char GSM_AMR_RATSCCH_MARKER[] = "10010110001";

size_t gsm_amr_get_mode_bits(uint8_t mode) {
    return GSM_AMR_MODE_BITS[mode];
}

const uint8_t *gsm_amr_get_bit_order(uint8_t mode) {
    return GSM_AMR_BIT_ORDERS[mode];
}

static uint8_t gsm_amr_get_in_band(const GSMAmrFrame *frame) {
    return frame->is_indication ? frame->mode_indication : frame->mode_command;
}

static void gsm_amr_set_in_band(GSMAmrFrame *frame, uint8_t value) {
    if (frame->is_indication) {
        frame->mode_indication = value;
    } else {
        frame->mode_command = value;
    }
}

static void gsm_amr_put_in_band(uint16_t code, size_t code_bits, uint8_t *coded, size_t count) {
    for (size_t k = 0; k < count; k++)
        coded[k] = (code >> (k % code_bits)) & 1;
}

static void gsm_amr_put_marker(const char *sequence, uint8_t field[GSM_AMR_FIELD_BITS]) {
    size_t length = strlen(sequence);

    for (size_t k = 0; k < GSM_AMR_FIELD_BITS; k++)
        field[k] = sequence[k % length] == '1';
}

static void gsm_amr_encode_message(const uint8_t bits[GSM_AMR_MESSAGE_BITS], uint8_t field[GSM_AMR_FIELD_BITS]) {
    uint8_t uncoded[GSM_AMR_MESSAGE_UNCODED_BITS];

    memcpy(uncoded, bits, GSM_AMR_MESSAGE_BITS);
    gsm_crc_to_bits(gsm_crc(bits, GSM_AMR_MESSAGE_BITS, GSM_AMR_MESSAGE_POLYNOMIAL, GSM_AMR_MESSAGE_PARITY_BITS),
        GSM_AMR_MESSAGE_PARITY_BITS, &uncoded[GSM_AMR_MESSAGE_BITS]);
    gsm_conv_encode(&GSM_CONV_AMR_QUARTER_G3, uncoded, GSM_AMR_MESSAGE_UNCODED_BITS, field);
}

static bool gsm_amr_decode_message(const uint8_t field[GSM_AMR_FIELD_BITS], uint8_t bits[GSM_AMR_MESSAGE_BITS]) {
    uint8_t uncoded[GSM_AMR_MESSAGE_UNCODED_BITS];
    uint8_t parity[GSM_AMR_MESSAGE_PARITY_BITS];

    gsm_conv_decode(&GSM_CONV_AMR_QUARTER_G3, field, GSM_AMR_MESSAGE_UNCODED_BITS, uncoded);
    memcpy(bits, uncoded, GSM_AMR_MESSAGE_BITS);
    gsm_crc_to_bits(gsm_crc(bits, GSM_AMR_MESSAGE_BITS, GSM_AMR_MESSAGE_POLYNOMIAL, GSM_AMR_MESSAGE_PARITY_BITS),
        GSM_AMR_MESSAGE_PARITY_BITS, parity);
    return memcmp(parity, &uncoded[GSM_AMR_MESSAGE_BITS], sizeof(parity)) == 0;
}

/* The bits d(k) of a speech frame, without the bits of the in-band data that come first in the block. */
static void gsm_amr_encode_speech(const GSMAmrFrame *frame, const GSMAmrCoding *coding, uint8_t *coded) {
    const uint8_t *order = GSM_AMR_BIT_ORDERS[frame->mode];
    size_t protected_bits = coding->protected_bits;
    size_t uncoded_bits = coding->class_1_bits + GSM_AMR_PARITY_BITS;
    size_t code_word_bits = coding->code->outputs_count * (uncoded_bits + coding->code->memory);
    uint8_t uncoded[GSM_AMR_FRAME_BITS_MAX + GSM_AMR_PARITY_BITS];
    uint8_t code_word[GSM_AMR_CODE_WORD_BITS_MAX];
    size_t next_punctured = 0;

    for (size_t k = 0; k < coding->class_1_bits; k++)
        uncoded[k < protected_bits ? k : k + GSM_AMR_PARITY_BITS] = frame->bits[order[k]];
    gsm_crc_to_bits(gsm_crc(uncoded, protected_bits, GSM_AMR_POLYNOMIAL, GSM_AMR_PARITY_BITS), GSM_AMR_PARITY_BITS,
        &uncoded[protected_bits]);
    gsm_conv_encode(coding->code, uncoded, uncoded_bits, code_word);

    for (size_t k = 0; k < code_word_bits; k++) {
        if (next_punctured < coding->punctured_count && coding->punctured[next_punctured] == k) {
            next_punctured++;
        } else {
            *coded++ = code_word[k];
        }
    }
    for (size_t k = coding->class_1_bits; k < GSM_AMR_MODE_BITS[frame->mode]; k++)
        *coded++ = frame->bits[order[k]];
}

static bool gsm_amr_decode_speech(const uint8_t *coded, const GSMAmrCoding *coding, GSMAmrFrame *frame) {
    const uint8_t *order = GSM_AMR_BIT_ORDERS[frame->mode];
    size_t protected_bits = coding->protected_bits;
    size_t uncoded_bits = coding->class_1_bits + GSM_AMR_PARITY_BITS;
    size_t code_word_bits = coding->code->outputs_count * (uncoded_bits + coding->code->memory);
    uint8_t code_word[GSM_AMR_CODE_WORD_BITS_MAX];
    uint8_t uncoded[GSM_AMR_FRAME_BITS_MAX + GSM_AMR_PARITY_BITS];
    uint8_t parity[GSM_AMR_PARITY_BITS];
    size_t next_punctured = 0;

    for (size_t k = 0; k < code_word_bits; k++) {
        if (next_punctured < coding->punctured_count && coding->punctured[next_punctured] == k) {
            code_word[k] = GSM_SOFT_BIT_UNKNOWN;
            next_punctured++;
        } else {
            code_word[k] = *coded++;
        }
    }
    gsm_conv_decode(coding->code, code_word, uncoded_bits, uncoded);

    for (size_t k = 0; k < coding->class_1_bits; k++)
        frame->bits[order[k]] = uncoded[k < protected_bits ? k : k + GSM_AMR_PARITY_BITS];
    for (size_t k = coding->class_1_bits; k < GSM_AMR_MODE_BITS[frame->mode]; k++)
        frame->bits[order[k]] = *coded++ >= GSM_SOFT_BIT_THRESHOLD;
    gsm_crc_to_bits(gsm_crc(uncoded, protected_bits, GSM_AMR_POLYNOMIAL, GSM_AMR_PARITY_BITS), GSM_AMR_PARITY_BITS,
        parity);
    return memcmp(parity, &uncoded[protected_bits], sizeof(parity)) == 0;
}

/* The value whose code, repeated over @count bits, is nearest to the received bits. */
static uint8_t gsm_amr_find_in_band(
    const uint8_t *soft_bits,
    size_t count,
    const uint16_t codes[GSM_AMR_SET_MODES],
    size_t code_bits,
    uint32_t *best_cost
) {
    uint8_t best = 0;

    *best_cost = UINT32_MAX;
    for (uint8_t value = 0; value < GSM_AMR_SET_MODES; value++) {
        uint32_t cost = 0;

        for (size_t k = 0; k < count; k++)
            cost += gsm_soft_bit_cost(soft_bits[k], (codes[value] >> (k % code_bits)) & 1);
        if (cost < *best_cost) {
            *best_cost = cost;
            best = value;
        }
    }
    return best;
}

static uint8_t gsm_amr_find_sid_in_band(const uint8_t soft_bits[GSM_AMR_SID_IN_BAND_BITS]) {
    uint32_t cost;

    return gsm_amr_find_in_band(soft_bits, GSM_AMR_SID_IN_BAND_BITS, GSM_AMR_SID_IN_BAND_CODES,
        GSM_AMR_SID_IN_BAND_BITS, &cost);
}

/* A known sequence is there if at most a quarter of its bits are wrong. Half of them are in other bits. */
static bool gsm_amr_is_near(uint32_t cost, size_t bits_count) {
    return cost <= bits_count * GSM_SOFT_BIT_ONE / 4;
}

/* ONSET and SID_FIRST_P2 only repeat their in-band data. */
static bool gsm_amr_find_repeated_in_band(const uint8_t *soft_bits, size_t count, uint8_t *value) {
    uint32_t cost;
    uint8_t best = gsm_amr_find_in_band(soft_bits, count, GSM_AMR_SID_IN_BAND_CODES, GSM_AMR_SID_IN_BAND_BITS, &cost);

    if (!gsm_amr_is_near(cost, count))
        return false;
    *value = best;
    return true;
}

/* Looks at every bit of the field that @step reaches from @start. */
static bool gsm_amr_has_marker(
    const uint8_t field[GSM_AMR_FIELD_BITS],
    const char *sequence,
    size_t start,
    size_t step
) {
    size_t length = strlen(sequence);
    uint32_t cost = 0;

    for (size_t k = start; k < GSM_AMR_FIELD_BITS; k += step)
        cost += gsm_soft_bit_cost(field[k], sequence[k % length] == '1');
    return gsm_amr_is_near(cost, GSM_AMR_FIELD_BITS / step);
}

/* 45.003 3.9.1 to 3.9.3: a half block has groups of four bits out of eight. */
static void gsm_afs_interleave_half(
    const uint8_t bits[GSM_AMR_HALF_BITS],
    size_t half,
    uint8_t data[GSM_TCH_FS_HALF_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];

    for (size_t i = 0; i < GSM_AMR_HALF_BITS; i++)
        coded[i / 4 * 8 + half * 4 + i % 4] = bits[i];
    gsm_tch_fs_interleave_half(coded, half, false, data);
}

static void gsm_afs_deinterleave_half(
    const uint8_t soft_bits[GSM_TCH_FS_HALF_BURSTS][GSM_BURST_DATA_BITS],
    size_t half,
    uint8_t bits[GSM_AMR_HALF_BITS]
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];

    gsm_tch_fs_deinterleave_half(soft_bits, half, coded);
    for (size_t i = 0; i < GSM_AMR_HALF_BITS; i++)
        bits[i] = coded[i / 4 * 8 + half * 4 + i % 4];
}

/* The marker and the message of SID_UPDATE and RATSCCH, each after the in-band data of its half. */
static void gsm_amr_encode_marked_message(
    const GSMAmrFrame *frame,
    const char *marker,
    uint8_t marker_bits[GSM_AMR_HALF_BITS],
    uint8_t message_bits[GSM_AMR_HALF_BITS]
) {
    gsm_amr_put_in_band(GSM_AMR_SID_IN_BAND_CODES[frame->mode_indication], GSM_AMR_SID_IN_BAND_BITS, marker_bits,
        GSM_AMR_SID_IN_BAND_BITS);
    gsm_amr_put_marker(marker, &marker_bits[GSM_AMR_SID_IN_BAND_BITS]);
    gsm_amr_put_in_band(GSM_AMR_SID_IN_BAND_CODES[frame->mode_command], GSM_AMR_SID_IN_BAND_BITS, message_bits,
        GSM_AMR_SID_IN_BAND_BITS);
    gsm_amr_encode_message(frame->bits, &message_bits[GSM_AMR_SID_IN_BAND_BITS]);
}

static bool gsm_amr_decode_marked_message(
    GSMAmrFrame *frame,
    const uint8_t marker_bits[GSM_AMR_HALF_BITS],
    const uint8_t message_bits[GSM_AMR_HALF_BITS]
) {
    frame->mode_indication = gsm_amr_find_sid_in_band(marker_bits);
    frame->mode_command = gsm_amr_find_sid_in_band(message_bits);
    return gsm_amr_decode_message(&message_bits[GSM_AMR_SID_IN_BAND_BITS], frame->bits);
}

void gsm_tch_afs_encode(const GSMAmrFrame *frame, uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]) {
    uint16_t sid_in_band_code = GSM_AMR_SID_IN_BAND_CODES[gsm_amr_get_in_band(frame)];
    uint8_t coded[GSM_XCCH_CODED_BITS];
    uint8_t marker_bits[GSM_AMR_HALF_BITS];
    uint8_t message_bits[GSM_AMR_HALF_BITS];

    switch (frame->type) {
        case GSM_AMR_SPEECH:
            gsm_amr_put_in_band(GSM_AFS_IN_BAND_CODES[gsm_amr_get_in_band(frame)], GSM_AFS_IN_BAND_BITS, coded,
                GSM_AFS_IN_BAND_BITS);
            gsm_amr_encode_speech(frame, &GSM_AFS_CODINGS[frame->mode], &coded[GSM_AFS_IN_BAND_BITS]);
            gsm_tch_fs_interleave_half(coded, 0, false, data);
            gsm_tch_fs_interleave_half(coded, 1, false, &data[GSM_TCH_FS_HALF_BURSTS]);
            break;
        case GSM_AMR_SID_FIRST:
            gsm_amr_put_in_band(sid_in_band_code, GSM_AMR_SID_IN_BAND_BITS, marker_bits, GSM_AMR_SID_IN_BAND_BITS);
            gsm_amr_put_marker(GSM_AMR_SID_MARKER, &marker_bits[GSM_AMR_SID_IN_BAND_BITS]);
            gsm_afs_interleave_half(marker_bits, 0, data);
            break;
        case GSM_AMR_SID_UPDATE:
            gsm_amr_encode_marked_message(frame, GSM_AMR_SID_MARKER, marker_bits, message_bits);
            gsm_afs_interleave_half(message_bits, 0, data);
            gsm_afs_interleave_half(marker_bits, 1, data);
            break;
        case GSM_AMR_ONSET:
            gsm_amr_put_in_band(GSM_AMR_SID_IN_BAND_CODES[frame->mode_indication], GSM_AMR_SID_IN_BAND_BITS,
                marker_bits, GSM_AMR_HALF_BITS);
            gsm_afs_interleave_half(marker_bits, 1, data);
            break;
        case GSM_AMR_RATSCCH:
            gsm_amr_encode_marked_message(frame, GSM_AMR_RATSCCH_MARKER, coded, &coded[GSM_AMR_HALF_BITS]);
            gsm_tch_fs_interleave_half(coded, 0, false, data);
            gsm_tch_fs_interleave_half(coded, 1, false, &data[GSM_TCH_FS_HALF_BURSTS]);
            break;
        case GSM_AMR_SID_FIRST_P2:
        case GSM_AMR_SID_FIRST_INHIBIT:
        case GSM_AMR_SID_UPDATE_INHIBIT:
        case GSM_AMR_RATSCCH_DATA:
            g_assert_not_reached();
    }
}

bool gsm_tch_afs_decode(
    const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    const uint8_t modes[GSM_AMR_SET_MODES],
    GSMAmrFrame *frame
) {
    uint8_t coded[GSM_XCCH_CODED_BITS];
    uint8_t even_bits[GSM_AMR_HALF_BITS];
    uint8_t odd_bits[GSM_AMR_HALF_BITS];
    uint32_t cost;

    gsm_afs_deinterleave_half(soft_bits, 0, even_bits);
    if (gsm_amr_has_marker(&even_bits[GSM_AMR_SID_IN_BAND_BITS], GSM_AMR_SID_MARKER, 0, 1)) {
        frame->type = GSM_AMR_SID_FIRST;
        gsm_amr_set_in_band(frame, gsm_amr_find_sid_in_band(even_bits));
        return true;
    }

    gsm_afs_deinterleave_half(soft_bits, 1, odd_bits);
    if (gsm_amr_has_marker(&odd_bits[GSM_AMR_SID_IN_BAND_BITS], GSM_AMR_SID_MARKER, 0, 1)) {
        frame->type = GSM_AMR_SID_UPDATE;
        return gsm_amr_decode_marked_message(frame, odd_bits, even_bits);
    }

    gsm_tch_fs_deinterleave_half(soft_bits, 0, coded);
    gsm_tch_fs_deinterleave_half(&soft_bits[GSM_TCH_FS_HALF_BURSTS], 1, coded);
    if (gsm_amr_has_marker(&coded[GSM_AMR_SID_IN_BAND_BITS], GSM_AMR_RATSCCH_MARKER, 0, 1)) {
        frame->type = GSM_AMR_RATSCCH;
        return gsm_amr_decode_marked_message(frame, coded, &coded[GSM_AMR_HALF_BITS]);
    }

    gsm_amr_find_repeated_in_band(odd_bits, GSM_AMR_HALF_BITS, &frame->mode_indication);
    frame->type = GSM_AMR_SPEECH;
    gsm_amr_set_in_band(frame,
        gsm_amr_find_in_band(coded, GSM_AFS_IN_BAND_BITS, GSM_AFS_IN_BAND_CODES, GSM_AFS_IN_BAND_BITS, &cost));
    frame->mode = modes[frame->mode_indication];
    return gsm_amr_decode_speech(&coded[GSM_AFS_IN_BAND_BITS], &GSM_AFS_CODINGS[frame->mode], frame);
}

static void gsm_ahs_interleave(
    const uint8_t coded[GSM_TCH_HS_CODED_BITS],
    uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    gsm_tch_hs_interleave_half(coded, 0, data);
    gsm_tch_hs_interleave_half(coded, 1, &data[GSM_TCH_HS_HALF_BURSTS]);
}

/* 45.003 3.10.2 and 3.10.5: the second half of a frame with @marker in the bursts of the next one. */
static void gsm_ahs_encode_inhibition(
    uint8_t in_band,
    const char *marker,
    uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t coded[GSM_TCH_HS_CODED_BITS];

    gsm_amr_put_in_band(GSM_AMR_SID_IN_BAND_CODES[in_band], GSM_AMR_SID_IN_BAND_BITS, coded, GSM_AMR_SID_IN_BAND_BITS);
    gsm_amr_put_marker(marker, &coded[GSM_AMR_SID_IN_BAND_BITS]);
    gsm_tch_hs_interleave_half(coded, 1, data);
}

/* 45.003 3.10.4 and 3.10.6: one half of the bits repeats the in-band data. */
static void gsm_ahs_encode_repeated_in_band(
    uint8_t in_band,
    size_t half,
    uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    uint8_t repeated[GSM_TCH_HS_CODED_BITS / 2];
    uint8_t coded[GSM_TCH_HS_CODED_BITS];

    gsm_amr_put_in_band(GSM_AMR_SID_IN_BAND_CODES[in_band], GSM_AMR_SID_IN_BAND_BITS, repeated, sizeof(repeated));
    for (size_t k = 0; k < sizeof(repeated); k++)
        coded[2 * k + half] = repeated[k];
    gsm_tch_hs_interleave_half(coded, half, data);
}

static bool gsm_ahs_find_repeated_in_band(
    const uint8_t soft_bits[GSM_TCH_HS_HALF_BURSTS][GSM_BURST_DATA_BITS],
    size_t half,
    uint8_t *value
) {
    uint8_t coded[GSM_TCH_HS_CODED_BITS];
    uint8_t repeated[GSM_TCH_HS_CODED_BITS / 2];

    gsm_tch_hs_deinterleave_half(soft_bits, half, coded);
    for (size_t k = 0; k < sizeof(repeated); k++)
        repeated[k] = coded[2 * k + half];
    return gsm_amr_find_repeated_in_band(repeated, sizeof(repeated), value);
}

void gsm_tch_ahs_encode(const GSMAmrFrame *frame, uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]) {
    uint8_t in_band = gsm_amr_get_in_band(frame);
    uint8_t coded[GSM_TCH_HS_CODED_BITS];
    uint8_t message_bits[GSM_AMR_HALF_BITS];

    switch (frame->type) {
        case GSM_AMR_SPEECH:
            gsm_amr_put_in_band(GSM_AHS_IN_BAND_CODES[in_band], GSM_AHS_IN_BAND_BITS, coded, GSM_AHS_IN_BAND_BITS);
            gsm_amr_encode_speech(frame, &GSM_AHS_CODINGS[frame->mode], &coded[GSM_AHS_IN_BAND_BITS]);
            gsm_ahs_interleave(coded, data);
            break;
        case GSM_AMR_SID_FIRST:
        case GSM_AMR_RATSCCH:
            gsm_amr_put_in_band(GSM_AMR_SID_IN_BAND_CODES[in_band], GSM_AMR_SID_IN_BAND_BITS, coded,
                GSM_AMR_SID_IN_BAND_BITS);
            gsm_amr_put_marker(frame->type == GSM_AMR_RATSCCH ? GSM_AMR_RATSCCH_MARKER : GSM_AMR_SID_MARKER,
                &coded[GSM_AMR_SID_IN_BAND_BITS]);
            gsm_ahs_interleave(coded, data);
            break;
        case GSM_AMR_SID_FIRST_P2:
            gsm_ahs_encode_repeated_in_band(in_band, 0, data);
            break;
        case GSM_AMR_SID_FIRST_INHIBIT:
            gsm_ahs_encode_inhibition(in_band, GSM_AMR_INVERTED_SID_MARKER, data);
            break;
        case GSM_AMR_SID_UPDATE:
            gsm_amr_encode_marked_message(frame, GSM_AMR_INVERTED_SID_MARKER, coded, message_bits);
            gsm_ahs_interleave(coded, data);
            gsm_tch_hs_interleave_half(message_bits, 0, &data[GSM_TCH_HS_HALF_BURSTS]);
            gsm_tch_hs_interleave_half(message_bits, 1, data);
            break;
        case GSM_AMR_SID_UPDATE_INHIBIT:
            gsm_ahs_encode_inhibition(frame->mode_indication, GSM_AMR_SID_MARKER, data);
            break;
        case GSM_AMR_ONSET:
            gsm_ahs_encode_repeated_in_band(frame->mode_indication, 1, data);
            break;
        case GSM_AMR_RATSCCH_DATA:
            gsm_amr_put_in_band(GSM_AMR_SID_IN_BAND_CODES[in_band], GSM_AMR_SID_IN_BAND_BITS, coded,
                GSM_AMR_SID_IN_BAND_BITS);
            gsm_amr_encode_message(frame->bits, &coded[GSM_AMR_SID_IN_BAND_BITS]);
            gsm_ahs_interleave(coded, data);
            break;
    }
}

/* The marker that a SID frame has in each half tells its type and whether its second half was inhibited. */
static bool gsm_ahs_find_sid_type(const uint8_t field[GSM_AMR_FIELD_BITS], GSMAmrFrameType *type) {
    bool is_even_first = gsm_amr_has_marker(field, GSM_AMR_SID_MARKER, 0, 2);
    bool is_odd_first = gsm_amr_has_marker(field, GSM_AMR_SID_MARKER, 1, 2);
    bool is_even_update = gsm_amr_has_marker(field, GSM_AMR_INVERTED_SID_MARKER, 0, 2);
    bool is_odd_update = gsm_amr_has_marker(field, GSM_AMR_INVERTED_SID_MARKER, 1, 2);

    if (is_even_first && is_odd_first) {
        *type = GSM_AMR_SID_FIRST;
    } else if (is_even_first && is_odd_update) {
        *type = GSM_AMR_SID_FIRST_INHIBIT;
    } else if (is_even_update && is_odd_update) {
        *type = GSM_AMR_SID_UPDATE;
    } else if (is_even_update && is_odd_first) {
        *type = GSM_AMR_SID_UPDATE_INHIBIT;
    } else {
        return false;
    }
    return true;
}

static bool gsm_ahs_decode_sid(
    const uint8_t soft_bits[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    const uint8_t coded[GSM_TCH_HS_CODED_BITS],
    GSMAmrFrame *frame
) {
    uint8_t message_bits[GSM_AMR_HALF_BITS];

    switch (frame->type) {
        case GSM_AMR_SID_UPDATE:
            gsm_tch_hs_deinterleave_half(&soft_bits[GSM_TCH_HS_HALF_BURSTS], 0, message_bits);
            gsm_tch_hs_deinterleave_half(soft_bits, 1, message_bits);
            return gsm_amr_decode_marked_message(frame, coded, message_bits);
        case GSM_AMR_SID_UPDATE_INHIBIT:
            frame->mode_indication = gsm_amr_find_sid_in_band(coded);
            return true;
        default:
            gsm_amr_set_in_band(frame, gsm_amr_find_sid_in_band(coded));
            return true;
    }
}

bool gsm_tch_ahs_decode(
    const uint8_t soft_bits[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    const uint8_t modes[GSM_AMR_SET_MODES],
    GSMAmrFrame *frame
) {
    GSMAmrFrameType previous_type = frame->type;
    uint8_t coded[GSM_TCH_HS_CODED_BITS];
    uint8_t in_band;
    uint32_t cost;

    gsm_tch_hs_deinterleave_half(soft_bits, 0, coded);
    gsm_tch_hs_deinterleave_half(&soft_bits[GSM_TCH_HS_HALF_BURSTS], 1, coded);

    if (previous_type == GSM_AMR_RATSCCH) {
        frame->type = GSM_AMR_RATSCCH_DATA;
        gsm_amr_set_in_band(frame, gsm_amr_find_sid_in_band(coded));
        return gsm_amr_decode_message(&coded[GSM_AMR_SID_IN_BAND_BITS], frame->bits);
    }
    if (previous_type == GSM_AMR_SID_FIRST && gsm_ahs_find_repeated_in_band(soft_bits, 0, &in_band)) {
        frame->type = GSM_AMR_SID_FIRST_P2;
        gsm_amr_set_in_band(frame, in_band);
        return true;
    }
    if (gsm_amr_has_marker(&coded[GSM_AMR_SID_IN_BAND_BITS], GSM_AMR_RATSCCH_MARKER, 0, 1)) {
        frame->type = GSM_AMR_RATSCCH;
        gsm_amr_set_in_band(frame, gsm_amr_find_sid_in_band(coded));
        return true;
    }
    if (gsm_ahs_find_sid_type(&coded[GSM_AMR_SID_IN_BAND_BITS], &frame->type))
        return gsm_ahs_decode_sid(soft_bits, coded, frame);

    gsm_ahs_find_repeated_in_band(soft_bits, 1, &frame->mode_indication);
    frame->type = GSM_AMR_SPEECH;
    gsm_amr_set_in_band(frame,
        gsm_amr_find_in_band(coded, GSM_AHS_IN_BAND_BITS, GSM_AHS_IN_BAND_CODES, GSM_AHS_IN_BAND_BITS, &cost));
    frame->mode = modes[frame->mode_indication];
    return frame->mode < GSM_AMR_HS_MODES &&
        gsm_amr_decode_speech(&coded[GSM_AHS_IN_BAND_BITS], &GSM_AHS_CODINGS[frame->mode], frame);
}
