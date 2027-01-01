#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// BQ27000
// TI bq27000 battery gauge
/* Command key, cleared when the command is accepted */
#define BQ27000_CTRL                0x00

/* Command that a key in CTRL starts */
#define BQ27000_MODE                0x01
#define BQ27000_MODE_SHIP           BIT(0)   // Enter ship mode
#define BQ27000_MODE_SHIP_SHIFT     0
#define BQ27000_MODE_FRST           BIT(1)   // Full reset
#define BQ27000_MODE_FRST_SHIFT     1
#define BQ27000_MODE_POR            BIT(2)   // A power-on reset has happened
#define BQ27000_MODE_POR_SHIFT      2
#define BQ27000_MODE_PRST           BIT(3)   // Partial reset
#define BQ27000_MODE_PRST_SHIFT     3
#define BQ27000_MODE_DONE           BIT(4)   // Key A9: set NAC to LMD; key 56 (CIO): measure the internal offset
#define BQ27000_MODE_DONE_SHIFT     4
#define BQ27000_MODE_WRTNAC         BIT(5)   // Key A9: copy AR to NAC; key 56 (CEO): measure the external offset
#define BQ27000_MODE_WRTNAC_SHIFT   5
#define BQ27000_MODE_GPSTAT         BIT(6)   // State of the GPIO pin
#define BQ27000_MODE_GPSTAT_SHIFT   6
#define BQ27000_MODE_GPIEN          BIT(7)   // The GPIO pin is an input
#define BQ27000_MODE_GPIEN_SHIFT    7

/* At-rate current, 3.57 uV / RS */
#define BQ27000_ARL                 0x02

/* At-rate current, high byte */
#define BQ27000_ARH                 0x03

/* Time to empty at the at-rate current, minutes */
#define BQ27000_ARTTEL              0x04

/* Time to empty at the at-rate current, high byte */
#define BQ27000_ARTTEH              0x05

/* Temperature, 0.25 K */
#define BQ27000_TEMPL               0x06

/* Temperature, high byte */
#define BQ27000_TEMPH               0x07

/* Battery voltage, mV */
#define BQ27000_VOLTL               0x08

/* Battery voltage, high byte */
#define BQ27000_VOLTH               0x09

/* Status flags */
#define BQ27000_FLAGS               0x0A
#define BQ27000_FLAGS_EDVF          BIT(0)   // The battery is empty
#define BQ27000_FLAGS_EDVF_SHIFT    0
#define BQ27000_FLAGS_EDV1          BIT(1)   // First end-of-discharge voltage reached
#define BQ27000_FLAGS_EDV1_SHIFT    1
#define BQ27000_FLAGS_VDQ           BIT(2)   // The discharge is valid for learning the capacity
#define BQ27000_FLAGS_VDQ_SHIFT     2
#define BQ27000_FLAGS_CALIP         BIT(3)   // Offset calibration in progress
#define BQ27000_FLAGS_CALIP_SHIFT   3
#define BQ27000_FLAGS_CI            BIT(4)   // The capacity has not been learned
#define BQ27000_FLAGS_CI_SHIFT      4
#define BQ27000_FLAGS_IMIN          BIT(5)   // The charge current has tapered off
#define BQ27000_FLAGS_IMIN_SHIFT    5
#define BQ27000_FLAGS_NOACT         BIT(6)   // No current flows
#define BQ27000_FLAGS_NOACT_SHIFT   6
#define BQ27000_FLAGS_CHGS          BIT(7)   // The battery is being charged
#define BQ27000_FLAGS_CHGS_SHIFT    7

/* Relative state of charge, percent */
#define BQ27000_RSOC                0x0B

/* Nominal available capacity, 3.57 uVh / RS */
#define BQ27000_NACL                0x0C

/* Nominal available capacity, high byte */
#define BQ27000_NACH                0x0D

/* NAC compensated for the discharge rate */
#define BQ27000_CACDL               0x0E

/* NAC compensated for the discharge rate, high byte */
#define BQ27000_CACDH               0x0F

/* CACD compensated for the temperature */
#define BQ27000_CACTL               0x10

/* CACD compensated for the temperature, high byte */
#define BQ27000_CACTH               0x11

/* Last measured discharge, 3.57 uVh / RS */
#define BQ27000_LMDL                0x12

/* Last measured discharge, high byte */
#define BQ27000_LMDH                0x13

/* Average current, 3.57 uV / RS */
#define BQ27000_AIL                 0x14

/* Average current, high byte */
#define BQ27000_AIH                 0x15

/* Time to empty, minutes */
#define BQ27000_TTEL                0x16

/* Time to empty, high byte */
#define BQ27000_TTEH                0x17

/* Time to full, minutes */
#define BQ27000_TTFL                0x18

/* Time to full, high byte */
#define BQ27000_TTFH                0x19

/* Standby current, 3.57 uV / RS */
#define BQ27000_SIL                 0x1A

/* Standby current, high byte */
#define BQ27000_SIH                 0x1B

/* Time to empty in standby, minutes */
#define BQ27000_STTEL               0x1C

/* Time to empty in standby, high byte */
#define BQ27000_STTEH               0x1D

/* Maximum load current, 3.57 uV / RS */
#define BQ27000_MLIL                0x1E

/* Maximum load current, high byte */
#define BQ27000_MLIH                0x1F

/* Time to empty at the maximum load, minutes */
#define BQ27000_MLTTEL              0x20

/* Time to empty at the maximum load, high byte */
#define BQ27000_MLTTEH              0x21

/* Available energy, 29.2 uV^2h / RS */
#define BQ27000_SAEL                0x22

/* Available energy, high byte */
#define BQ27000_SAEH                0x23

/* Average power, 29.2 uV^2 / RS */
#define BQ27000_APL                 0x24

/* Average power, high byte */
#define BQ27000_APH                 0x25

/* Time to empty at constant power, minutes */
#define BQ27000_TTECPL              0x26

/* Time to empty at constant power, high byte */
#define BQ27000_TTECPH              0x27

/* Cycles since the capacity was learned */
#define BQ27000_CYCLL               0x28

/* Cycles since the capacity was learned, high byte */
#define BQ27000_CYCLH               0x29

/* Cycles since a full reset */
#define BQ27000_CYCTL               0x2A

/* Cycles since a full reset, high byte */
#define BQ27000_CYCTH               0x2B

/* State of charge from CACT, percent */
#define BQ27000_CSOC                0x2C

/* DD enables writes to the EEPROM */
#define BQ27000_EE_EN               0x6E

/* EEPROM: initial LMD, high byte */
#define BQ27000_ILMD                0x76

/* EEPROM: EDVF threshold */
#define BQ27000_SEDVF               0x77

/* EEPROM: EDV1 threshold */
#define BQ27000_SEDV1               0x78

/* EEPROM: initial standby current */
#define BQ27000_ISLC                0x79

/* EEPROM: digital magnitude filter and self-discharge rate */
#define BQ27000_DMFSD               0x7A

/* EEPROM: taper current */
#define BQ27000_TAPER               0x7B

/* EEPROM: pack configuration */
#define BQ27000_PKCFG               0x7C

/* EEPROM: initial maximum load current */
#define BQ27000_IMLC                0x7D

/* EEPROM: discharge rate compensation */
#define BQ27000_DCOMP               0x7E

/* EEPROM: temperature compensation */
#define BQ27000_TCOMP               0x7F

extern const DebugRegs bq27000_debug_regs;
