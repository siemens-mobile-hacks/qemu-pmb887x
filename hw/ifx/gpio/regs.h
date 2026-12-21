#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// GPIO [MOD_NUM=F023, MOD_REV=00, MOD_32BIT=C0]
// GPIO [MOD_NUM=F023, MOD_REV=32, MOD_32BIT=C0]
// Port Control Logic
#define GPIO_IO_SIZE                        0x00100000
/* Clock Control Register */
#define GPIO_CLC                            0x00

/* Module Identifier Register */
#define GPIO_ID                             0x08

#define GPIO_MON_CR1                        0x10
#define GPIO_MON_CR1_SIGNAL_SELECT          (0x7F << 0)
#define GPIO_MON_CR1_SIGNAL_SELECT_SHIFT    0
#define GPIO_MON_CR1_BLOCK_SELECT           (0xF << 8)
#define GPIO_MON_CR1_BLOCK_SELECT_SHIFT     8
#define GPIO_MON_CR1_PDPU                   (0x3 << 13)
#define GPIO_MON_CR1_PDPU_SHIFT             13
#define GPIO_MON_CR1_PDPU_NONE              0x0
#define GPIO_MON_CR1_PDPU_PULLUP            0x2000
#define GPIO_MON_CR1_PDPU_PULLDOWN          0x4000
#define GPIO_MON_CR1_ENAQ                   (1 << 15)
#define GPIO_MON_CR1_ENAQ_SHIFT             15
#define GPIO_MON_CR1_ENAQ_OUTPUT_ENABLED    0x0
#define GPIO_MON_CR1_ENAQ_TRISTATE          0x8000

#define GPIO_MON_CR2                        0x14
#define GPIO_MON_CR2_SIGNAL_SELECT          (0x7F << 0)
#define GPIO_MON_CR2_SIGNAL_SELECT_SHIFT    0
#define GPIO_MON_CR2_BLOCK_SELECT           (0xF << 8)
#define GPIO_MON_CR2_BLOCK_SELECT_SHIFT     8
#define GPIO_MON_CR2_PDPU                   (0x3 << 13)
#define GPIO_MON_CR2_PDPU_SHIFT             13
#define GPIO_MON_CR2_PDPU_NONE              0x0
#define GPIO_MON_CR2_PDPU_PULLUP            0x2000
#define GPIO_MON_CR2_PDPU_PULLDOWN          0x4000
#define GPIO_MON_CR2_ENAQ                   (1 << 15)
#define GPIO_MON_CR2_ENAQ_SHIFT             15
#define GPIO_MON_CR2_ENAQ_OUTPUT_ENABLED    0x0
#define GPIO_MON_CR2_ENAQ_TRISTATE          0x8000

#define GPIO_MON_CR3                        0x18
#define GPIO_MON_CR3_SIGNAL_SELECT          (0x7F << 0)
#define GPIO_MON_CR3_SIGNAL_SELECT_SHIFT    0
#define GPIO_MON_CR3_BLOCK_SELECT           (0xF << 8)
#define GPIO_MON_CR3_BLOCK_SELECT_SHIFT     8
#define GPIO_MON_CR3_PDPU                   (0x3 << 13)
#define GPIO_MON_CR3_PDPU_SHIFT             13
#define GPIO_MON_CR3_PDPU_NONE              0x0
#define GPIO_MON_CR3_PDPU_PULLUP            0x2000
#define GPIO_MON_CR3_PDPU_PULLDOWN          0x4000
#define GPIO_MON_CR3_ENAQ                   (1 << 15)
#define GPIO_MON_CR3_ENAQ_SHIFT             15
#define GPIO_MON_CR3_ENAQ_OUTPUT_ENABLED    0x0
#define GPIO_MON_CR3_ENAQ_TRISTATE          0x8000

#define GPIO_MON_CR4                        0x1C
#define GPIO_MON_CR4_SIGNAL_SELECT          (0x7F << 0)
#define GPIO_MON_CR4_SIGNAL_SELECT_SHIFT    0
#define GPIO_MON_CR4_BLOCK_SELECT           (0xF << 8)
#define GPIO_MON_CR4_BLOCK_SELECT_SHIFT     8
#define GPIO_MON_CR4_PDPU                   (0x3 << 13)
#define GPIO_MON_CR4_PDPU_SHIFT             13
#define GPIO_MON_CR4_PDPU_NONE              0x0
#define GPIO_MON_CR4_PDPU_PULLUP            0x2000
#define GPIO_MON_CR4_PDPU_PULLDOWN          0x4000
#define GPIO_MON_CR4_ENAQ                   (1 << 15)
#define GPIO_MON_CR4_ENAQ_SHIFT             15
#define GPIO_MON_CR4_ENAQ_OUTPUT_ENABLED    0x0
#define GPIO_MON_CR4_ENAQ_TRISTATE          0x8000

#define GPIO_PIN0                           0x20
#define GPIO_PIN1                           0x24
#define GPIO_PIN2                           0x28
#define GPIO_PIN3                           0x2C
#define GPIO_PIN4                           0x30
#define GPIO_PIN5                           0x34
#define GPIO_PIN6                           0x38
#define GPIO_PIN7                           0x3C
#define GPIO_PIN8                           0x40
#define GPIO_PIN9                           0x44
#define GPIO_PIN10                          0x48
#define GPIO_PIN11                          0x4C
#define GPIO_PIN12                          0x50
#define GPIO_PIN13                          0x54
#define GPIO_PIN14                          0x58
#define GPIO_PIN15                          0x5C
#define GPIO_PIN16                          0x60
#define GPIO_PIN17                          0x64
#define GPIO_PIN18                          0x68
#define GPIO_PIN19                          0x6C
#define GPIO_PIN20                          0x70
#define GPIO_PIN21                          0x74
#define GPIO_PIN22                          0x78
#define GPIO_PIN23                          0x7C
#define GPIO_PIN24                          0x80
#define GPIO_PIN25                          0x84
#define GPIO_PIN26                          0x88
#define GPIO_PIN27                          0x8C
#define GPIO_PIN28                          0x90
#define GPIO_PIN29                          0x94
#define GPIO_PIN30                          0x98
#define GPIO_PIN31                          0x9C
#define GPIO_PIN32                          0xA0
#define GPIO_PIN33                          0xA4
#define GPIO_PIN34                          0xA8
#define GPIO_PIN35                          0xAC
#define GPIO_PIN36                          0xB0
#define GPIO_PIN37                          0xB4
#define GPIO_PIN38                          0xB8
#define GPIO_PIN39                          0xBC
#define GPIO_PIN40                          0xC0
#define GPIO_PIN41                          0xC4
#define GPIO_PIN42                          0xC8
#define GPIO_PIN43                          0xCC
#define GPIO_PIN44                          0xD0
#define GPIO_PIN45                          0xD4
#define GPIO_PIN46                          0xD8
#define GPIO_PIN47                          0xDC
#define GPIO_PIN48                          0xE0
#define GPIO_PIN49                          0xE4
#define GPIO_PIN50                          0xE8
#define GPIO_PIN51                          0xEC
#define GPIO_PIN52                          0xF0
#define GPIO_PIN53                          0xF4
#define GPIO_PIN54                          0xF8
#define GPIO_PIN55                          0xFC
#define GPIO_PIN56                          0x100
#define GPIO_PIN57                          0x104
#define GPIO_PIN58                          0x108
#define GPIO_PIN59                          0x10C
#define GPIO_PIN60                          0x110
#define GPIO_PIN61                          0x114
#define GPIO_PIN62                          0x118
#define GPIO_PIN63                          0x11C
#define GPIO_PIN64                          0x120
#define GPIO_PIN65                          0x124
#define GPIO_PIN66                          0x128
#define GPIO_PIN67                          0x12C
#define GPIO_PIN68                          0x130
#define GPIO_PIN69                          0x134
#define GPIO_PIN70                          0x138
#define GPIO_PIN71                          0x13C
#define GPIO_PIN72                          0x140
#define GPIO_PIN73                          0x144
#define GPIO_PIN74                          0x148
#define GPIO_PIN75                          0x14C
#define GPIO_PIN76                          0x150
#define GPIO_PIN77                          0x154
#define GPIO_PIN78                          0x158
#define GPIO_PIN79                          0x15C
#define GPIO_PIN80                          0x160
#define GPIO_PIN81                          0x164
#define GPIO_PIN82                          0x168
#define GPIO_PIN83                          0x16C
#define GPIO_PIN84                          0x170
#define GPIO_PIN85                          0x174
#define GPIO_PIN86                          0x178
#define GPIO_PIN87                          0x17C
#define GPIO_PIN88                          0x180
#define GPIO_PIN89                          0x184
#define GPIO_PIN90                          0x188
#define GPIO_PIN91                          0x18C
#define GPIO_PIN92                          0x190
#define GPIO_PIN93                          0x194
#define GPIO_PIN94                          0x198
#define GPIO_PIN95                          0x19C
#define GPIO_PIN96                          0x1A0
#define GPIO_PIN97                          0x1A4
#define GPIO_PIN98                          0x1A8
#define GPIO_PIN99                          0x1AC
#define GPIO_PIN100                         0x1B0
#define GPIO_PIN101                         0x1B4
#define GPIO_PIN102                         0x1B8
#define GPIO_PIN103                         0x1BC
#define GPIO_PIN104                         0x1C0
#define GPIO_PIN105                         0x1C4
#define GPIO_PIN106                         0x1C8
#define GPIO_PIN107                         0x1CC
#define GPIO_PIN108                         0x1D0
#define GPIO_PIN109                         0x1D4
#define GPIO_PIN110                         0x1D8
#define GPIO_PIN111                         0x1DC
#define GPIO_PIN112                         0x1E0
#define GPIO_PIN113                         0x1E4
#define GPIO_IS                             (0x7 << 0)
#define GPIO_IS_SHIFT                       0
#define GPIO_IS_NONE                        0x0
#define GPIO_IS_ALT0                        0x1
#define GPIO_IS_ALT1                        0x2
#define GPIO_IS_ALT2                        0x3
#define GPIO_IS_ALT3                        0x4
#define GPIO_IS_ALT4                        0x5
#define GPIO_IS_ALT5                        0x6
#define GPIO_IS_ALT6                        0x7
#define GPIO_OS                             (0x7 << 4)
#define GPIO_OS_SHIFT                       4
#define GPIO_OS_NONE                        0x0
#define GPIO_OS_ALT0                        0x10
#define GPIO_OS_ALT1                        0x20
#define GPIO_OS_ALT2                        0x30
#define GPIO_OS_ALT3                        0x40
#define GPIO_OS_ALT4                        0x50
#define GPIO_OS_ALT5                        0x60
#define GPIO_OS_ALT6                        0x70
#define GPIO_PS                             (1 << 8)
#define GPIO_PS_SHIFT                       8
#define GPIO_PS_ALT                         0x0
#define GPIO_PS_MANUAL                      0x100
#define GPIO_DATA                           (1 << 9)
#define GPIO_DATA_SHIFT                     9
#define GPIO_DATA_LOW                       0x0
#define GPIO_DATA_HIGH                      0x200
#define GPIO_DIR                            (1 << 10)
#define GPIO_DIR_SHIFT                      10
#define GPIO_DIR_IN                         0x0
#define GPIO_DIR_OUT                        0x400
#define GPIO_PPEN                           (1 << 12)
#define GPIO_PPEN_SHIFT                     12
#define GPIO_PPEN_PUSHPULL                  0x0
#define GPIO_PPEN_OPENDRAIN                 0x1000
#define GPIO_PDPU                           (0x3 << 13)
#define GPIO_PDPU_SHIFT                     13
#define GPIO_PDPU_NONE                      0x0
#define GPIO_PDPU_PULLUP                    0x2000
#define GPIO_PDPU_PULLDOWN                  0x4000
#define GPIO_ENAQ                           (1 << 15)
#define GPIO_ENAQ_SHIFT                     15
#define GPIO_ENAQ_OFF                       0x0
#define GPIO_ENAQ_OUTPUT_ENABLED            0x0
#define GPIO_ENAQ_ON                        0x8000
#define GPIO_ENAQ_TRISTATE                  0x8000

extern const DebugRegs ifx_gpio_debug_regs;
