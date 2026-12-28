#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// RTR6250
// Qualcomm RTR6250 GSM transceiver and WCDMA transmitter
/* Writing 0 resets the chip */
#define RTR6250_RESET                                   0x00

/* Chip identification */
#define RTR6250_ID                                      0x01
#define RTR6250_ID_SLAVE_ID                             MAKE_64BIT_MASK(0, 6)    // Slave address, 0x0A
#define RTR6250_ID_SLAVE_ID_SHIFT                       0

/* Power saving of the charge pumps */
#define RTR6250_PLL_CP_POWER_SAVE                       0x02

/* Upper byte of the PLL1 divider: GSM and WCDMA transmit */
#define RTR6250_PLLN1_TX1                               0x03

/* Lower byte of the PLL1 divider */
#define RTR6250_PLLN2_TX1                               0x04

/* Reference divider of PLL1: 0x1E, 0x1B for the GSM850 transmitter, 0x20 for WCDMA2100 */
#define RTR6250_PLLR1_TX1                               0x06

/* Charge pump of PLL1 */
#define RTR6250_PLLCP_TX1                               0x07
#define RTR6250_PLLCP_TX1_FAST_LOCK                     MAKE_64BIT_MASK(0, 2)    // Fast lock
#define RTR6250_PLLCP_TX1_FAST_LOCK_SHIFT               0
#define RTR6250_PLLCP_TX1_CURRENT                       MAKE_64BIT_MASK(2, 6)    // Charge pump current
#define RTR6250_PLLCP_TX1_CURRENT_SHIFT                 2

/* Operating mode */
#define RTR6250_MODE_CTL                                0x0A
#define RTR6250_MODE_CTL_BAND_PATH                      MAKE_64BIT_MASK(0, 4)    // Band and direction in GSM
#define RTR6250_MODE_CTL_BAND_PATH_SHIFT                0
#define RTR6250_MODE_CTL_BAND_PATH_GSM900_TX            0x4
#define RTR6250_MODE_CTL_BAND_PATH_DCS1800_TX           0x5
#define RTR6250_MODE_CTL_BAND_PATH_GSM900_RX            0x6
#define RTR6250_MODE_CTL_BAND_PATH_DCS1800_RX           0x7
#define RTR6250_MODE_CTL_BAND_PATH_GSM850_TX            0x8
#define RTR6250_MODE_CTL_BAND_PATH_PCS1900_TX           0x9
#define RTR6250_MODE_CTL_BAND_PATH_GSM850_RX            0xA
#define RTR6250_MODE_CTL_BAND_PATH_PCS1900_RX           0xB
#define RTR6250_MODE_CTL_STATE                          MAKE_64BIT_MASK(4, 4)    // Operating state
#define RTR6250_MODE_CTL_STATE_SHIFT                    4
#define RTR6250_MODE_CTL_STATE_GSM                      0x80

/* Local oscillator in WCDMA: 0x03 2100, 0x13 1900 and 1800, 0x33 850 */
#define RTR6250_LO_GEN                                  0x0D

/* Resonant circuit of the local oscillator */
#define RTR6250_LO_GEN_TANK_CTL                         0x0E
#define RTR6250_LO_GEN_TANK_CTL_DYN_RANGE_LO            MAKE_64BIT_MASK(0, 3)    // Lower bits of the dynamic range
#define RTR6250_LO_GEN_TANK_CTL_DYN_RANGE_LO_SHIFT      0
#define RTR6250_LO_GEN_TANK_CTL_TANK                    MAKE_64BIT_MASK(3, 5)    // Resonant circuit
#define RTR6250_LO_GEN_TANK_CTL_TANK_SHIFT              3

/* Current of the local oscillator */
#define RTR6250_LO_GEN_I_CTL                            0x0F
#define RTR6250_LO_GEN_I_CTL_DYN_RANGE_HI               MAKE_64BIT_MASK(0, 2)    // Upper bits of the dynamic range
#define RTR6250_LO_GEN_I_CTL_DYN_RANGE_HI_SHIFT         0
#define RTR6250_LO_GEN_I_CTL_CURRENT                    MAKE_64BIT_MASK(2, 6)    // Current (width inferred)
#define RTR6250_LO_GEN_I_CTL_CURRENT_SHIFT              2

/* Chip revision */
#define RTR6250_REVISION                                0x11

/* 0x30 with an RFR6250 as the second chip */
#define RTR6250_PLLN0_RX1                               0x12

/* Upper byte of the PLL2 divider: WCDMA receive */
#define RTR6250_PLLN1_RX1                               0x13

/* Lower byte of the PLL2 divider */
#define RTR6250_PLLN2_RX1                               0x14

/* Reference divider of PLL2: 0x18 for WCDMA2100, 0x30 for the other bands */
#define RTR6250_PLLR1_RX1                               0x16

/* Charge pump of PLL2 */
#define RTR6250_PLLCP_RX1                               0x17
#define RTR6250_PLLCP_RX1_FAST_LOCK                     MAKE_64BIT_MASK(0, 2)    // Fast lock
#define RTR6250_PLLCP_RX1_FAST_LOCK_SHIFT               0
#define RTR6250_PLLCP_RX1_CURRENT                       MAKE_64BIT_MASK(2, 6)    // Charge pump current
#define RTR6250_PLLCP_RX1_CURRENT_SHIFT                 2

/* Internal oscillator */
#define RTR6250_INT_VCO_CALIBRATE_1                     0x1A
#define RTR6250_INT_VCO_CALIBRATE_1_VCO_CURRENT         MAKE_64BIT_MASK(0, 7)    // Current of the oscillator (width inferred)
#define RTR6250_INT_VCO_CALIBRATE_1_VCO_CURRENT_SHIFT   0
#define RTR6250_INT_VCO_CALIBRATE_1_UNK7                BIT(7)                   // Always set
#define RTR6250_INT_VCO_CALIBRATE_1_UNK7_SHIFT          7

/* Lock of the PLLs */
#define RTR6250_LOCK_STATUS                             0x20
#define RTR6250_LOCK_STATUS_PLL2                        BIT(6)                   // PLL2 is locked
#define RTR6250_LOCK_STATUS_PLL2_SHIFT                  6
#define RTR6250_LOCK_STATUS_PLL1                        BIT(7)                   // PLL1 is locked
#define RTR6250_LOCK_STATUS_PLL1_SHIFT                  7

/* Lock detector of the receive PLL */
#define RTR6250_PLLLD_RX1                               0x23

/* External oscillator, 0xD5 with an RFR6250 */
#define RTR6250_EXT_VCO_CTL                             0x24

/* Bias of the local oscillator */
#define RTR6250_LO_GEN_BIAS_CTL                         0x27

/* Resonant circuit of the upconverter */
#define RTR6250_UPC_TANK_ADJ                            0x29

/* GSM900 input */
#define RTR6250_RXFE_EGSM_CTL                           0x41
#define RTR6250_RXFE_EGSM_CTL_LNA_MIX                   MAKE_64BIT_MASK(0, 2)    // Mixer current
#define RTR6250_RXFE_EGSM_CTL_LNA_MIX_SHIFT             0
#define RTR6250_RXFE_EGSM_CTL_LNA_BIAS                  MAKE_64BIT_MASK(2, 2)    // Bias of the amplifier
#define RTR6250_RXFE_EGSM_CTL_LNA_BIAS_SHIFT            2
#define RTR6250_RXFE_EGSM_CTL_LO_COM_MODE               MAKE_64BIT_MASK(4, 4)    // Common mode of the local oscillator (width inferred)
#define RTR6250_RXFE_EGSM_CTL_LO_COM_MODE_SHIFT         4

/* GSM850 input */
#define RTR6250_RXFE_GCELL_CTL                          0x42
#define RTR6250_RXFE_GCELL_CTL_LNA_MIX                  MAKE_64BIT_MASK(0, 2)    // Mixer current
#define RTR6250_RXFE_GCELL_CTL_LNA_MIX_SHIFT            0
#define RTR6250_RXFE_GCELL_CTL_LNA_BIAS                 MAKE_64BIT_MASK(2, 2)    // Bias of the amplifier
#define RTR6250_RXFE_GCELL_CTL_LNA_BIAS_SHIFT           2
#define RTR6250_RXFE_GCELL_CTL_LO_COM_MODE              MAKE_64BIT_MASK(4, 4)    // Common mode of the local oscillator (width inferred)
#define RTR6250_RXFE_GCELL_CTL_LO_COM_MODE_SHIFT        4

/* Common mode of the input amplifiers */
#define RTR6250_RXFE_ALL_LNA_COM_MODE                   0x43
#define RTR6250_RXFE_ALL_LNA_COM_MODE_PCS1900           MAKE_64BIT_MASK(0, 2)
#define RTR6250_RXFE_ALL_LNA_COM_MODE_PCS1900_SHIFT     0
#define RTR6250_RXFE_ALL_LNA_COM_MODE_GSM850            MAKE_64BIT_MASK(2, 2)
#define RTR6250_RXFE_ALL_LNA_COM_MODE_GSM850_SHIFT      2
#define RTR6250_RXFE_ALL_LNA_COM_MODE_DCS1800           MAKE_64BIT_MASK(4, 2)
#define RTR6250_RXFE_ALL_LNA_COM_MODE_DCS1800_SHIFT     4
#define RTR6250_RXFE_ALL_LNA_COM_MODE_GSM900            MAKE_64BIT_MASK(6, 2)
#define RTR6250_RXFE_ALL_LNA_COM_MODE_GSM900_SHIFT      6

/* DCS1800 input */
#define RTR6250_RXFE_DCS_CTL                            0x45
#define RTR6250_RXFE_DCS_CTL_LNA_MIX                    MAKE_64BIT_MASK(0, 2)    // Mixer current
#define RTR6250_RXFE_DCS_CTL_LNA_MIX_SHIFT              0
#define RTR6250_RXFE_DCS_CTL_LNA_BIAS                   MAKE_64BIT_MASK(2, 3)    // Bias of the amplifier
#define RTR6250_RXFE_DCS_CTL_LNA_BIAS_SHIFT             2
#define RTR6250_RXFE_DCS_CTL_LO_COM_MODE                MAKE_64BIT_MASK(5, 3)    // Common mode of the local oscillator (width inferred)
#define RTR6250_RXFE_DCS_CTL_LO_COM_MODE_SHIFT          5

/* PCS1900 input */
#define RTR6250_RXFE_GPCS_CTL                           0x46
#define RTR6250_RXFE_GPCS_CTL_LNA_MIX                   MAKE_64BIT_MASK(0, 2)    // Mixer current
#define RTR6250_RXFE_GPCS_CTL_LNA_MIX_SHIFT             0
#define RTR6250_RXFE_GPCS_CTL_LNA_BIAS                  MAKE_64BIT_MASK(2, 3)    // Bias of the amplifier
#define RTR6250_RXFE_GPCS_CTL_LNA_BIAS_SHIFT            2
#define RTR6250_RXFE_GPCS_CTL_LO_COM_MODE               MAKE_64BIT_MASK(5, 3)    // Common mode of the local oscillator (width inferred)
#define RTR6250_RXFE_GPCS_CTL_LO_COM_MODE_SHIFT         5

/* PCS1900 input */
#define RTR6250_RXFE_GPCS_CTL2                          0x47
#define RTR6250_RXFE_GPCS_CTL2_DE_Q                     MAKE_64BIT_MASK(6, 2)    // Quality factor (width inferred)
#define RTR6250_RXFE_GPCS_CTL2_DE_Q_SHIFT               6

/* Gain of the GSM receiver */
#define RTR6250_RX_GAIN                                 0x49

/* Mixer buffers of DCS1800 and GSM900 */
#define RTR6250_DCSEGSM_MIX_LO_BUF                      0x4D

/* Mixer buffers of PCS1900 and GSM850 */
#define RTR6250_GPCSGCELL_MIX_LO_BUF                    0x4E

/* Repeater of the local oscillator */
#define RTR6250_LO_REPEATER_CTL                         0x4F
#define RTR6250_LO_REPEATER_CTL_I_BOOST                 MAKE_64BIT_MASK(4, 2)    // Current boost (width inferred)
#define RTR6250_LO_REPEATER_CTL_I_BOOST_SHIFT           4
#define RTR6250_LO_REPEATER_CTL_LO_SWING                MAKE_64BIT_MASK(6, 2)    // Swing
#define RTR6250_LO_REPEATER_CTL_LO_SWING_SHIFT          6

/* Acquisition of the transmit loop */
#define RTR6250_TX_OPLL_ACQ                             0x53
#define RTR6250_TX_OPLL_ACQ_UNK5                        BIT(5)                   // Always 0
#define RTR6250_TX_OPLL_ACQ_UNK5_SHIFT                  5

/* Modulator: 0x20 and later 0x10 in every transmit burst */
#define RTR6250_TX_MOD_CTL2                             0x54

/* Charge pump of the transmit loop */
#define RTR6250_TX_OPLL_CP                              0x55
#define RTR6250_TX_OPLL_CP_CP_CTL                       MAKE_64BIT_MASK(0, 2)    // Control
#define RTR6250_TX_OPLL_CP_CP_CTL_SHIFT                 0
#define RTR6250_TX_OPLL_CP_CP_PD_I_ADJ                  MAKE_64BIT_MASK(2, 2)    // Current of the phase detector
#define RTR6250_TX_OPLL_CP_CP_PD_I_ADJ_SHIFT            2
#define RTR6250_TX_OPLL_CP_POLARITY                     BIT(4)                   // Polarity
#define RTR6250_TX_OPLL_CP_POLARITY_SHIFT               4

/* Resonant circuit of the transmit loop */
#define RTR6250_TX_OPLL_TANK                            0x5A
#define RTR6250_TX_OPLL_TANK_TANK_CTL                   MAKE_64BIT_MASK(1, 6)
#define RTR6250_TX_OPLL_TANK_TANK_CTL_SHIFT             1

/* DCS1800 input */
#define RTR6250_RXFE_DCS_CTL2                           0x5D
#define RTR6250_RXFE_DCS_CTL2_DE_Q                      MAKE_64BIT_MASK(6, 2)    // Quality factor (width inferred)
#define RTR6250_RXFE_DCS_CTL2_DE_Q_SHIFT                6

extern const DebugRegs rtr6250_debug_regs;
