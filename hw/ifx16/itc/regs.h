#pragma once

#include "qemu/debug-regs.h"

// ITC
// C166 interrupt controller
#define ITC_IO_SIZE         0x00000102
#define ITC_BNKSEL_BASE     0x100
#define ITC_BNKSEL0         ITC_BNKSEL_BASE
#define ITC_BNKSEL(n)       (ITC_BNKSEL_BASE + ((n) * 0x2))

/* Interrupt control of one source */
#define ITC_IC0             0x00
#define ITC_IC1             0x02
#define ITC_IC2             0x04
#define ITC_IC3             0x06
#define ITC_IC4             0x08
#define ITC_IC5             0x0A
#define ITC_IC6             0x0C
#define ITC_IC7             0x0E
#define ITC_IC8             0x10
#define ITC_IC9             0x12
#define ITC_IC10            0x14
#define ITC_IC11            0x16
#define ITC_IC12            0x18
#define ITC_IC13            0x1A
#define ITC_IC14            0x1C
#define ITC_IC15            0x1E
#define ITC_IC16            0x20
#define ITC_IC17            0x22
#define ITC_IC18            0x24
#define ITC_IC19            0x26
#define ITC_IC20            0x28
#define ITC_IC21            0x2A
#define ITC_IC22            0x2C
#define ITC_IC23            0x2E
#define ITC_IC24            0x30
#define ITC_IC25            0x32
#define ITC_IC26            0x34
#define ITC_IC27            0x36
#define ITC_IC28            0x38
#define ITC_IC29            0x3A
#define ITC_IC30            0x3C
#define ITC_IC31            0x3E
#define ITC_IC32            0x40
#define ITC_IC33            0x42
#define ITC_IC34            0x44
#define ITC_IC35            0x46
#define ITC_IC36            0x48
#define ITC_IC37            0x4A
#define ITC_IC38            0x4C
#define ITC_IC39            0x4E
#define ITC_IC40            0x50
#define ITC_IC41            0x52
#define ITC_IC42            0x54
#define ITC_IC43            0x56
#define ITC_IC44            0x58
#define ITC_IC45            0x5A
#define ITC_IC46            0x5C
#define ITC_IC47            0x5E
#define ITC_IC48            0x60
#define ITC_IC49            0x62
#define ITC_IC50            0x64
#define ITC_IC51            0x66
#define ITC_IC52            0x68
#define ITC_IC53            0x6A
#define ITC_IC54            0x6C
#define ITC_IC55            0x6E
#define ITC_IC56            0x70
#define ITC_IC57            0x72
#define ITC_IC58            0x74
#define ITC_IC59            0x76
#define ITC_IC60            0x78
#define ITC_IC61            0x7A
#define ITC_IC62            0x7C
#define ITC_IC63            0x7E
#define ITC_IC64            0x80
#define ITC_IC65            0x82
#define ITC_IC66            0x84
#define ITC_IC67            0x86
#define ITC_IC68            0x88
#define ITC_IC69            0x8A
#define ITC_IC70            0x8C
#define ITC_IC71            0x8E
#define ITC_IC72            0x90
#define ITC_IC73            0x92
#define ITC_IC74            0x94
#define ITC_IC75            0x96
#define ITC_IC76            0x98
#define ITC_IC77            0x9A
#define ITC_IC78            0x9C
#define ITC_IC79            0x9E
#define ITC_IC80            0xA0
#define ITC_IC81            0xA2
#define ITC_IC82            0xA4
#define ITC_IC83            0xA6
#define ITC_IC84            0xA8
#define ITC_IC85            0xAA
#define ITC_IC86            0xAC
#define ITC_IC87            0xAE
#define ITC_IC88            0xB0
#define ITC_IC89            0xB2
#define ITC_IC90            0xB4
#define ITC_IC91            0xB6
#define ITC_IC92            0xB8
#define ITC_IC93            0xBA
#define ITC_IC94            0xBC
#define ITC_IC95            0xBE
#define ITC_IC96            0xC0
#define ITC_IC97            0xC2
#define ITC_IC98            0xC4
#define ITC_IC99            0xC6
#define ITC_IC100           0xC8
#define ITC_IC101           0xCA
#define ITC_IC102           0xCC
#define ITC_IC103           0xCE
#define ITC_IC104           0xD0
#define ITC_IC105           0xD2
#define ITC_IC106           0xD4
#define ITC_IC107           0xD6
#define ITC_IC108           0xD8
#define ITC_IC109           0xDA
#define ITC_IC110           0xDC
#define ITC_IC111           0xDE
#define ITC_IC112           0xE0
#define ITC_IC113           0xE2
#define ITC_IC114           0xE4
#define ITC_IC115           0xE6
#define ITC_IC116           0xE8
#define ITC_IC117           0xEA
#define ITC_IC118           0xEC
#define ITC_IC119           0xEE
#define ITC_IC120           0xF0
#define ITC_IC121           0xF2
#define ITC_IC122           0xF4
#define ITC_IC123           0xF6
#define ITC_IC124           0xF8
#define ITC_IC125           0xFA
#define ITC_IC126           0xFC
#define ITC_IC127           0xFE
#define ITC_IC_GLVL         (0x3 << 0)                       // Group level
#define ITC_IC_GLVL_SHIFT   0
#define ITC_IC_ILVL         (0xF << 2)                       // Interrupt priority level
#define ITC_IC_ILVL_SHIFT   2
#define ITC_IC_IE           (1 << 6)                         // Interrupt enable
#define ITC_IC_IE_SHIFT     6
#define ITC_IC_IR           (1 << 7)                         // Interrupt request
#define ITC_IC_IR_SHIFT     7
#define ITC_IC_GPX          (1 << 8)                         // Group priority extension
#define ITC_IC_GPX_SHIFT    8

extern const DebugRegs c166_itc_debug_regs;
