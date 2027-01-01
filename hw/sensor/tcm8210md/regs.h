#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// TCM8210MD
// Toshiba TCM8210MD (A) VGA CMOS camera module with camera signal processor
#define TCM8210MD_I2C_ADDR                          0x3C

/* No fields; the SX1 driver writes 0x00 five times right after the software reset */
#define TCM8210MD_UNK00                             0x00

/* Module version */
#define TCM8210MD_VERSION                           0x01
#define TCM8210MD_VERSION_VNUM                      MAKE_64BIT_MASK(4, 4)    // Version number
#define TCM8210MD_VERSION_VNUM_SHIFT                4

/* Frame rate, flicker frequency and input clock */
#define TCM8210MD_FRAME_CLOCK                       0x02
#define TCM8210MD_FRAME_CLOCK_ACFDET                BIT(0)                   // Flicker frequency detection
#define TCM8210MD_FRAME_CLOCK_ACFDET_SHIFT          0
#define TCM8210MD_FRAME_CLOCK_ACFDET_AUTO           0x0
#define TCM8210MD_FRAME_CLOCK_ACFDET_MANUAL         0x1
#define TCM8210MD_FRAME_CLOCK_DCLKP                 BIT(1)                   // DCLK polarity
#define TCM8210MD_FRAME_CLOCK_DCLKP_SHIFT           1
#define TCM8210MD_FRAME_CLOCK_DCLKP_NORMAL          0x0
#define TCM8210MD_FRAME_CLOCK_DCLKP_REVERSE         0x2
#define TCM8210MD_FRAME_CLOCK_ECK                   MAKE_64BIT_MASK(2, 4)    // EXTCLK frequency for the PLL
#define TCM8210MD_FRAME_CLOCK_ECK_SHIFT             2
#define TCM8210MD_FRAME_CLOCK_ECK_PLL_OFF           0x0
#define TCM8210MD_FRAME_CLOCK_ECK_MHZ_13            0x8
#define TCM8210MD_FRAME_CLOCK_ECK_MHZ_6_5           0xC
#define TCM8210MD_FRAME_CLOCK_ECK_MHZ_19_2          0x10
#define TCM8210MD_FRAME_CLOCK_ECK_MHZ_9_6           0x14
#define TCM8210MD_FRAME_CLOCK_ECK_MHZ_16_8          0x18
#define TCM8210MD_FRAME_CLOCK_ECK_MHZ_8_4           0x1C
#define TCM8210MD_FRAME_CLOCK_ECK_MHZ_19_44         0x20
#define TCM8210MD_FRAME_CLOCK_ECK_MHZ_9_72          0x24
#define TCM8210MD_FRAME_CLOCK_ACF                   BIT(6)                   // Fluorescent light frequency for flicker suppression
#define TCM8210MD_FRAME_CLOCK_ACF_SHIFT             6
#define TCM8210MD_FRAME_CLOCK_ACF_HZ_50             0x0
#define TCM8210MD_FRAME_CLOCK_ACF_HZ_60             0x40
#define TCM8210MD_FRAME_CLOCK_FPS                   BIT(7)                   // Frame rate
#define TCM8210MD_FRAME_CLOCK_FPS_SHIFT             7
#define TCM8210MD_FRAME_CLOCK_FPS_FPS_30            0x0
#define TCM8210MD_FRAME_CLOCK_FPS_FPS_15            0x80

/* Output enable, picture size and data format */
#define TCM8210MD_OUTPUT_FORMAT                     0x03
#define TCM8210MD_OUTPUT_FORMAT_CM                  BIT(0)                   // Colour mode
#define TCM8210MD_OUTPUT_FORMAT_CM_SHIFT            0
#define TCM8210MD_OUTPUT_FORMAT_CM_COLOR            0x0
#define TCM8210MD_OUTPUT_FORMAT_CM_BW               0x1
#define TCM8210MD_OUTPUT_FORMAT_PICFMT              BIT(1)                   // Data format: YUV422 sends U Y V Y per byte
#define TCM8210MD_OUTPUT_FORMAT_PICFMT_SHIFT        1
#define TCM8210MD_OUTPUT_FORMAT_PICFMT_YUV422       0x0
#define TCM8210MD_OUTPUT_FORMAT_PICFMT_RGB565       0x2
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ              MAKE_64BIT_MASK(2, 4)    // Picture size; (f) subsamples or filters the full frame, (z) crops its centre
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT        2
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_VGA          0x0
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_QVGA_FULL    0x4
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_QVGA_ZOOM    0x8
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_QQVGA_FULL   0xC
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_QQVGA_ZOOM   0x10
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_CIF_FULL     0x14
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_QCIF_FULL    0x18
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_QCIF_ZOOM    0x1C
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_SUBQCIF_FULL 0x20
#define TCM8210MD_OUTPUT_FORMAT_PICSIZ_SUBQCIF_ZOOM 0x24
#define TCM8210MD_OUTPUT_FORMAT_DATAHZ              BIT(6)                   // Data output drive
#define TCM8210MD_OUTPUT_FORMAT_DATAHZ_SHIFT        6
#define TCM8210MD_OUTPUT_FORMAT_DATAHZ_OUT          0x0
#define TCM8210MD_OUTPUT_FORMAT_DATAHZ_HI_Z         0x40
#define TCM8210MD_OUTPUT_FORMAT_DOUTSW              BIT(7)                   // Data output
#define TCM8210MD_OUTPUT_FORMAT_DOUTSW_SHIFT        7
#define TCM8210MD_OUTPUT_FORMAT_DOUTSW_ON           0x0
#define TCM8210MD_OUTPUT_FORMAT_DOUTSW_OFF          0x80

/* Image orientation and exposure length */
#define TCM8210MD_READOUT                           0x04
#define TCM8210MD_READOUT_V_LENGTH                  MAKE_64BIT_MASK(0, 4)    // Vertical length
#define TCM8210MD_READOUT_V_LENGTH_SHIFT            0
#define TCM8210MD_READOUT_ESRLSW                    MAKE_64BIT_MASK(4, 2)    // Exposure length
#define TCM8210MD_READOUT_ESRLSW_SHIFT              4
#define TCM8210MD_READOUT_ESRLSW_SHORT              0x0
#define TCM8210MD_READOUT_ESRLSW_LONG               0x10
#define TCM8210MD_READOUT_ESRLSW_EXTRA_LONG         0x20
#define TCM8210MD_READOUT_H_INV                     BIT(6)                   // Horizontal mirror
#define TCM8210MD_READOUT_H_INV_SHIFT               6
#define TCM8210MD_READOUT_V_INV                     BIT(7)                   // Vertical flip
#define TCM8210MD_READOUT_V_INV_SHIFT               7

/* ALC mode and electronic shutter, high part */
#define TCM8210MD_ALC_SHUTTER                       0x05
#define TCM8210MD_ALC_SHUTTER_ESRSPD                MAKE_64BIT_MASK(0, 5)    // Electronic shutter speed, bits 12:8
#define TCM8210MD_ALC_SHUTTER_ESRSPD_SHIFT          0
#define TCM8210MD_ALC_SHUTTER_ESRLIM                MAKE_64BIT_MASK(5, 2)    // Electronic shutter limit
#define TCM8210MD_ALC_SHUTTER_ESRLIM_SHIFT          5
#define TCM8210MD_ALC_SHUTTER_ALCSW                 BIT(7)                   // Automatic luminance control
#define TCM8210MD_ALC_SHUTTER_ALCSW_SHIFT           7
#define TCM8210MD_ALC_SHUTTER_ALCSW_AUTO            0x0
#define TCM8210MD_ALC_SHUTTER_ALCSW_MANUAL          0x80

/* Electronic shutter speed, low part */
#define TCM8210MD_SHUTTER                           0x06
#define TCM8210MD_SHUTTER_ESRSPD                    MAKE_64BIT_MASK(0, 8)    // Electronic shutter speed, bits 7:0
#define TCM8210MD_SHUTTER_ESRSPD_SHIFT              0

/* Analog gain */
#define TCM8210MD_GAIN                              0x07
#define TCM8210MD_GAIN_AG                           MAKE_64BIT_MASK(0, 8)    // Analog gain
#define TCM8210MD_GAIN_AG_SHIFT                     0

/* ALC metering area and level, high part */
#define TCM8210MD_ALC_MODE                          0x08
#define TCM8210MD_ALC_MODE_ALCH                     MAKE_64BIT_MASK(0, 4)    // ALC level, high part
#define TCM8210MD_ALC_MODE_ALCH_SHIFT               0
#define TCM8210MD_ALC_MODE_ALCMODE                  MAKE_64BIT_MASK(4, 2)    // Metering area
#define TCM8210MD_ALC_MODE_ALCMODE_SHIFT            4
#define TCM8210MD_ALC_MODE_ALCMODE_CENTER_WEIGHT    0x0
#define TCM8210MD_ALC_MODE_ALCMODE_AVERAGE          0x10
#define TCM8210MD_ALC_MODE_ALCMODE_CENTER_ONLY      0x20
#define TCM8210MD_ALC_MODE_ALCMODE_BACKLIGHT        0x30

/* ALC level, low part */
#define TCM8210MD_ALC_LEVEL                         0x09
#define TCM8210MD_ALC_LEVEL_ALCL                    MAKE_64BIT_MASK(0, 8)    // ALC level, low part
#define TCM8210MD_ALC_LEVEL_ALCL_SHIFT              0

/* Automatic white balance mode */
#define TCM8210MD_AWB_CONTROL                       0x0A
#define TCM8210MD_AWB_CONTROL_AWBSW                 BIT(7)                   // White balance
#define TCM8210MD_AWB_CONTROL_AWBSW_SHIFT           7
#define TCM8210MD_AWB_CONTROL_AWBSW_AUTO            0x0
#define TCM8210MD_AWB_CONTROL_AWBSW_MANUAL          0x80

/* Manual white balance red gain */
#define TCM8210MD_AWB_RED_GAIN                      0x0B
#define TCM8210MD_AWB_RED_GAIN_MRG                  MAKE_64BIT_MASK(0, 8)    // Red gain
#define TCM8210MD_AWB_RED_GAIN_MRG_SHIFT            0

/* Manual white balance blue gain */
#define TCM8210MD_AWB_BLUE_GAIN                     0x0C
#define TCM8210MD_AWB_BLUE_GAIN_MBG                 MAKE_64BIT_MASK(0, 8)    // Blue gain
#define TCM8210MD_AWB_BLUE_GAIN_MBG_SHIFT           0

/* Gamma correction */
#define TCM8210MD_GAMMA                             0x0D
#define TCM8210MD_GAMMA_GAMSW                       BIT(7)                   // Gamma correction
#define TCM8210MD_GAMMA_GAMSW_SHIFT                 7
#define TCM8210MD_GAMMA_GAMSW_ON                    0x0
#define TCM8210MD_GAMMA_GAMSW_OFF                   0x80

/* Horizontal edge enhancement gain */
#define TCM8210MD_H_DETAIL_GAIN                     0x0E
#define TCM8210MD_H_DETAIL_GAIN_HDTG                MAKE_64BIT_MASK(0, 8)    // Horizontal detail gain
#define TCM8210MD_H_DETAIL_GAIN_HDTG_SHIFT          0

/* Vertical edge enhancement gain */
#define TCM8210MD_V_DETAIL_GAIN                     0x0F
#define TCM8210MD_V_DETAIL_GAIN_VDTG                MAKE_64BIT_MASK(0, 8)    // Vertical detail gain
#define TCM8210MD_V_DETAIL_GAIN_VDTG_SHIFT          0

/* Edge enhancement coring */
#define TCM8210MD_DETAIL_CORING                     0x10
#define TCM8210MD_DETAIL_CORING_VDTCORE             MAKE_64BIT_MASK(0, 4)    // Vertical detail coring
#define TCM8210MD_DETAIL_CORING_VDTCORE_SHIFT       0
#define TCM8210MD_DETAIL_CORING_HDTCORE             MAKE_64BIT_MASK(4, 4)    // Horizontal detail coring
#define TCM8210MD_DETAIL_CORING_HDTCORE_SHIFT       4

/* Contrast */
#define TCM8210MD_CONTRAST                          0x11
#define TCM8210MD_CONTRAST_CONT                     MAKE_64BIT_MASK(0, 8)    // Contrast
#define TCM8210MD_CONTRAST_CONT_SHIFT               0

/* Brightness */
#define TCM8210MD_BRIGHTNESS                        0x12
#define TCM8210MD_BRIGHTNESS_BRIGHT                 MAKE_64BIT_MASK(0, 8)    // Brightness
#define TCM8210MD_BRIGHTNESS_BRIGHT_SHIFT           0

/* V colour axis correction */
#define TCM8210MD_V_HUE                             0x13
#define TCM8210MD_V_HUE_VHUE                        MAKE_64BIT_MASK(0, 7)    // V hue
#define TCM8210MD_V_HUE_VHUE_SHIFT                  0

/* U colour axis correction */
#define TCM8210MD_U_HUE                             0x14
#define TCM8210MD_U_HUE_UHUE                        MAKE_64BIT_MASK(0, 7)    // U hue
#define TCM8210MD_U_HUE_UHUE_SHIFT                  0

/* V chroma gain */
#define TCM8210MD_V_GAIN                            0x15
#define TCM8210MD_V_GAIN_VGAIN                      MAKE_64BIT_MASK(0, 6)    // V gain
#define TCM8210MD_V_GAIN_VGAIN_SHIFT                0

/* U chroma gain */
#define TCM8210MD_U_GAIN                            0x16
#define TCM8210MD_U_GAIN_UGAIN                      MAKE_64BIT_MASK(0, 6)    // U gain
#define TCM8210MD_U_GAIN_UGAIN_SHIFT                0

/* Chroma coring */
#define TCM8210MD_UV_CORING                         0x17
#define TCM8210MD_UV_CORING_UVCORE                  MAKE_64BIT_MASK(0, 4)    // Chroma coring
#define TCM8210MD_UV_CORING_UVCORE_SHIFT            0

/* Colour saturation */
#define TCM8210MD_SATURATION                        0x18
#define TCM8210MD_SATURATION_SATU                   MAKE_64BIT_MASK(0, 6)    // Saturation
#define TCM8210MD_SATURATION_SATU_SHIFT             0

/* Luminance processing mode */
#define TCM8210MD_LUMA_MODE                         0x19
#define TCM8210MD_LUMA_MODE_MIXHG                   MAKE_64BIT_MASK(0, 3)
#define TCM8210MD_LUMA_MODE_MIXHG_SHIFT             0
#define TCM8210MD_LUMA_MODE_YMODE                   MAKE_64BIT_MASK(4, 2)
#define TCM8210MD_LUMA_MODE_YMODE_SHIFT             4
#define TCM8210MD_LUMA_MODE_MHLPFSEL                BIT(6)
#define TCM8210MD_LUMA_MODE_MHLPFSEL_SHIFT          6
#define TCM8210MD_LUMA_MODE_MHMODE                  BIT(7)
#define TCM8210MD_LUMA_MODE_MHMODE_SHIFT            7

/* Lens shading correction level */
#define TCM8210MD_LENS_SHADING                      0x1A
#define TCM8210MD_LENS_SHADING_LENS                 MAKE_64BIT_MASK(0, 6)    // Lens shading correction
#define TCM8210MD_LENS_SHADING_LENS_SHIFT           0

/* AGC limit and lens shading gain */
#define TCM8210MD_GAIN_LIMIT                        0x1B
#define TCM8210MD_GAIN_LIMIT_LENSRGAIN              MAKE_64BIT_MASK(0, 4)    // Lens shading gain
#define TCM8210MD_GAIN_LIMIT_LENSRGAIN_SHIFT        0
#define TCM8210MD_GAIN_LIMIT_LENSRPOL               BIT(4)                   // Lens shading gain direction
#define TCM8210MD_GAIN_LIMIT_LENSRPOL_SHIFT         4
#define TCM8210MD_GAIN_LIMIT_LENSRPOL_GAIN_UP       0x0
#define TCM8210MD_GAIN_LIMIT_LENSRPOL_GAIN_DOWN     0x10
#define TCM8210MD_GAIN_LIMIT_AGLIM                  MAKE_64BIT_MASK(5, 3)    // AGC gain limit
#define TCM8210MD_GAIN_LIMIT_AGLIM_SHIFT            5

/* Exposure step for 50 Hz light (100 Hz flicker) */
#define TCM8210MD_BANDING_50HZ                      0x1C
#define TCM8210MD_BANDING_50HZ_ES100S               MAKE_64BIT_MASK(0, 8)    // Exposure step
#define TCM8210MD_BANDING_50HZ_ES100S_SHIFT         0

/* Exposure step for 60 Hz light (120 Hz flicker) */
#define TCM8210MD_BANDING_60HZ                      0x1D
#define TCM8210MD_BANDING_60HZ_ES120S               MAKE_64BIT_MASK(0, 8)    // Exposure step
#define TCM8210MD_BANDING_60HZ_ES120S_SHIFT         0

/* Synchronization codes, HSYNC and test pictures */
#define TCM8210MD_SYNC_CODE                         0x1E
#define TCM8210MD_SYNC_CODE_PICSEL                  MAKE_64BIT_MASK(0, 2)    // Test picture
#define TCM8210MD_SYNC_CODE_PICSEL_SHIFT            0
#define TCM8210MD_SYNC_CODE_PICSEL_COLORBAR         0x0
#define TCM8210MD_SYNC_CODE_PICSEL_RAMP1            0x1
#define TCM8210MD_SYNC_CODE_PICSEL_RAMP2            0x2
#define TCM8210MD_SYNC_CODE_TESPIC                  BIT(2)                   // Test picture output
#define TCM8210MD_SYNC_CODE_TESPIC_SHIFT            2
#define TCM8210MD_SYNC_CODE_TESPIC_NOT_OUT          0x0
#define TCM8210MD_SYNC_CODE_TESPIC_OUT              0x4
#define TCM8210MD_SYNC_CODE_HSYNCSEL                BIT(3)                   // HD pulse
#define TCM8210MD_SYNC_CODE_HSYNCSEL_SHIFT          3
#define TCM8210MD_SYNC_CODE_HSYNCSEL_NORMAL         0x0
#define TCM8210MD_SYNC_CODE_HSYNCSEL_H_BLANKING     0x8
#define TCM8210MD_SYNC_CODE_CODESEL                 BIT(4)                   // Code format
#define TCM8210MD_SYNC_CODE_CODESEL_SHIFT           4
#define TCM8210MD_SYNC_CODE_CODESEL_ORIGINAL        0x0
#define TCM8210MD_SYNC_CODE_CODESEL_ITU656          0x10
#define TCM8210MD_SYNC_CODE_CODESW                  BIT(5)                   // Synchronization codes in the data
#define TCM8210MD_SYNC_CODE_CODESW_SHIFT            5
#define TCM8210MD_SYNC_CODE_CODESW_OFF              0x0
#define TCM8210MD_SYNC_CODE_CODESW_OUT              0x20
#define TCM8210MD_SYNC_CODE_D_MASK                  MAKE_64BIT_MASK(6, 2)
#define TCM8210MD_SYNC_CODE_D_MASK_SHIFT            6

/* Sleep and software reset */
#define TCM8210MD_POWER                             0x1F
#define TCM8210MD_POWER_SRST                        BIT(6)                   // Software reset
#define TCM8210MD_POWER_SRST_SHIFT                  6
#define TCM8210MD_POWER_SLEEPSW                     BIT(7)                   // Sleep mode
#define TCM8210MD_POWER_SLEEPSW_SHIFT               7
#define TCM8210MD_POWER_SLEEPSW_ACTIVE              0x0
#define TCM8210MD_POWER_SLEEPSW_SLEEP               0x80

/* Timing generator: horizontal count */
#define TCM8210MD_H_NUM                             0x20
#define TCM8210MD_H_NUM_HNUM                        MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_H_NUM_HNUM_SHIFT                  0

/* Timing generator: horizontal phase HPPH, bits 7:0 */
#define TCM8210MD_HPPH                              0x21
#define TCM8210MD_HPPH_HPPH                         MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_HPPH_HPPH_SHIFT                   0

/* Timing generator: HPPH bit 8 and vertical phase VRRPH */
#define TCM8210MD_HPPH_VRRPH                        0x22
#define TCM8210MD_HPPH_VRRPH_VRRPH                  MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_HPPH_VRRPH_VRRPH_SHIFT            0
#define TCM8210MD_HPPH_VRRPH_HPPH                   BIT(7)                   // HPPH bit 8
#define TCM8210MD_HPPH_VRRPH_HPPH_SHIFT             7

/* Timing generator: horizontal display phase, bits 7:0 */
#define TCM8210MD_HDSPPH                            0x23
#define TCM8210MD_HDSPPH_HDSPPH                     MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_HDSPPH_HDSPPH_SHIFT               0

/* Timing generator: HDSPPH bit 8 and vertical display phase */
#define TCM8210MD_HDSPPH_VDSPPH                     0x24
#define TCM8210MD_HDSPPH_VDSPPH_VDSPPH              MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_HDSPPH_VDSPPH_VDSPPH_SHIFT        0
#define TCM8210MD_HDSPPH_VDSPPH_HDSPPH              BIT(7)                   // HDSPPH bit 8
#define TCM8210MD_HDSPPH_VDSPPH_HDSPPH_SHIFT        7

/* Timing generator: horizontal phase HAPRPH, bits 7:0 */
#define TCM8210MD_HAPRPH                            0x25
#define TCM8210MD_HAPRPH_HAPRPH                     MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_HAPRPH_HAPRPH_SHIFT               0

/* Timing generator: HAPRPH bit 8 */
#define TCM8210MD_HAPRPH_HIGH                       0x26
#define TCM8210MD_HAPRPH_HIGH_HAPRPH                BIT(7)                   // HAPRPH bit 8
#define TCM8210MD_HAPRPH_HIGH_HAPRPH_SHIFT          7

/* Timing generator: horizontal output phase, bits 7:0 */
#define TCM8210MD_HOUTPH                            0x27
#define TCM8210MD_HOUTPH_HOUTPH                     MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_HOUTPH_HOUTPH_SHIFT               0

/* Timing generator: HOUTPH bit 8 and vertical output phase */
#define TCM8210MD_HOUTPH_VOUTPH                     0x28
#define TCM8210MD_HOUTPH_VOUTPH_VOUTPH              MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_HOUTPH_VOUTPH_VOUTPH_SHIFT        0
#define TCM8210MD_HOUTPH_VOUTPH_HOUTPH              BIT(7)                   // HOUTPH bit 8
#define TCM8210MD_HOUTPH_VOUTPH_HOUTPH_SHIFT        7

/* Flash trigger pulse FSSTB */
#define TCM8210MD_FLASH_STROBE                      0x29
#define TCM8210MD_FLASH_STROBE_FSSTBPH              MAKE_64BIT_MASK(0, 4)    // FSSTB phase in lines
#define TCM8210MD_FLASH_STROBE_FSSTBPH_SHIFT        0
#define TCM8210MD_FLASH_STROBE_FSSTBPOL             BIT(6)                   // FSSTB polarity
#define TCM8210MD_FLASH_STROBE_FSSTBPOL_SHIFT       6
#define TCM8210MD_FLASH_STROBE_FSSTBPOL_NORMAL      0x0
#define TCM8210MD_FLASH_STROBE_FSSTBPOL_INVERT      0x40
#define TCM8210MD_FLASH_STROBE_FSSTBSW              BIT(7)                   // FSSTB output
#define TCM8210MD_FLASH_STROBE_FSSTBSW_SHIFT        7
#define TCM8210MD_FLASH_STROBE_FSSTBSW_NOT_OUT      0x0
#define TCM8210MD_FLASH_STROBE_FSSTBSW_OUT          0x80

/* Flash trigger pulse width */
#define TCM8210MD_FLASH_STROBE_WIDTH                0x2A
#define TCM8210MD_FLASH_STROBE_WIDTH_FSSTBW         MAKE_64BIT_MASK(0, 4)    // FSSTB width in lines
#define TCM8210MD_FLASH_STROBE_WIDTH_FSSTBW_SHIFT   0

/* SCMD, bits 19:16 */
#define TCM8210MD_SCMD_HIGH                         0x2B
#define TCM8210MD_SCMD_HIGH_SCMD                    MAKE_64BIT_MASK(0, 4)
#define TCM8210MD_SCMD_HIGH_SCMD_SHIFT              0

/* SCMD, bits 15:8 */
#define TCM8210MD_SCMD_MID                          0x2C
#define TCM8210MD_SCMD_MID_SCMD                     MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_SCMD_MID_SCMD_SHIFT               0

/* SCMD, bits 7:0 */
#define TCM8210MD_SCMD_LOW                          0x2D
#define TCM8210MD_SCMD_LOW_SCMD                     MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_SCMD_LOW_SCMD_SHIFT               0

/* Test register */
#define TCM8210MD_TEST_2E                           0x2E
#define TCM8210MD_TEST_2E_TROM                      MAKE_64BIT_MASK(0, 2)
#define TCM8210MD_TEST_2E_TROM_SHIFT                0
#define TCM8210MD_TEST_2E_TCRAM                     BIT(2)
#define TCM8210MD_TEST_2E_TCRAM_SHIFT               2
#define TCM8210MD_TEST_2E_TCSBIN                    BIT(3)
#define TCM8210MD_TEST_2E_TCSBIN_SHIFT              3
#define TCM8210MD_TEST_2E_TCPEROSW                  MAKE_64BIT_MASK(4, 3)
#define TCM8210MD_TEST_2E_TCPEROSW_SHIFT            4
#define TCM8210MD_TEST_2E_TCSB1L                    BIT(7)
#define TCM8210MD_TEST_2E_TCSB1L_SHIFT              7

/* Test register */
#define TCM8210MD_TEST_2F                           0x2F
#define TCM8210MD_TEST_2F_TACDET                    MAKE_64BIT_MASK(0, 2)
#define TCM8210MD_TEST_2F_TACDET_SHIFT              0
#define TCM8210MD_TEST_2F_TWBG                      BIT(2)
#define TCM8210MD_TEST_2F_TWBG_SHIFT                2
#define TCM8210MD_TEST_2F_TWBS                      BIT(3)
#define TCM8210MD_TEST_2F_TWBS_SHIFT                3
#define TCM8210MD_TEST_2F_TALCRST                   BIT(4)
#define TCM8210MD_TEST_2F_TALCRST_SHIFT             4
#define TCM8210MD_TEST_2F_TCPERAGC                  BIT(5)
#define TCM8210MD_TEST_2F_TCPERAGC_SHIFT            5
#define TCM8210MD_TEST_2F_TSPCHK                    BIT(6)
#define TCM8210MD_TEST_2F_TSPCHK_SHIFT              6
#define TCM8210MD_TEST_2F_TCRAMS                    BIT(7)
#define TCM8210MD_TEST_2F_TCRAMS_SHIFT              7

/* Test register */
#define TCM8210MD_TEST_30                           0x30
#define TCM8210MD_TEST_30_TCSB                      MAKE_64BIT_MASK(0, 4)
#define TCM8210MD_TEST_30_TCSB_SHIFT                0
#define TCM8210MD_TEST_30_TGAMROM                   BIT(6)
#define TCM8210MD_TEST_30_TGAMROM_SHIFT             6
#define TCM8210MD_TEST_30_PCMODE                    BIT(7)
#define TCM8210MD_TEST_30_PCMODE_SHIFT              7
#define TCM8210MD_TEST_30_PCMODE_NORMAL             0x0
#define TCM8210MD_TEST_30_PCMODE_DAFC               0x80

/* Test register */
#define TCM8210MD_TEST_31                           0x31
#define TCM8210MD_TEST_31_TDISP                     MAKE_64BIT_MASK(0, 2)
#define TCM8210MD_TEST_31_TDISP_SHIFT               0
#define TCM8210MD_TEST_31_PBDISP                    MAKE_64BIT_MASK(2, 2)
#define TCM8210MD_TEST_31_PBDISP_SHIFT              2
#define TCM8210MD_TEST_31_TALCOSW                   MAKE_64BIT_MASK(4, 3)
#define TCM8210MD_TEST_31_TALCOSW_SHIFT             4
#define TCM8210MD_TEST_31_TALCDISP                  BIT(7)
#define TCM8210MD_TEST_31_TALCDISP_SHIFT            7

/* Current electronic shutter, bits 14:8 */
#define TCM8210MD_SHUTTER_OUT_HIGH                  0x32
#define TCM8210MD_SHUTTER_OUT_HIGH_ESROUT           MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_SHUTTER_OUT_HIGH_ESROUT_SHIFT     0

/* Current electronic shutter, bits 7:0 */
#define TCM8210MD_SHUTTER_OUT_LOW                   0x33
#define TCM8210MD_SHUTTER_OUT_LOW_ESROUT            MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_SHUTTER_OUT_LOW_ESROUT_SHIFT      0

/* Current analog gain */
#define TCM8210MD_GAIN_OUT                          0x34
#define TCM8210MD_GAIN_OUT_AGOUT                    MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_GAIN_OUT_AGOUT_SHIFT              0

/* Current digital gain */
#define TCM8210MD_DIGITAL_GAIN_OUT                  0x35
#define TCM8210MD_DIGITAL_GAIN_OUT_DGOUT            MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_DIGITAL_GAIN_OUT_DGOUT_SHIFT      0

/* Current ALC reference value */
#define TCM8210MD_ALC_DATA                          0x36
#define TCM8210MD_ALC_DATA_ALCDATA                  MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_ALC_DATA_ALCDATA_SHIFT            0

/* Current AWB R-Y reference value */
#define TCM8210MD_AWB_RY_DATA                       0x37
#define TCM8210MD_AWB_RY_DATA_AWBRYDA               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_AWB_RY_DATA_AWBRYDA_SHIFT         0

/* Current AWB B-Y reference value */
#define TCM8210MD_AWB_BY_DATA                       0x38
#define TCM8210MD_AWB_BY_DATA_AWBBYDA               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_AWB_BY_DATA_AWBBYDA_SHIFT         0

/* Flickerless ALC */
#define TCM8210MD_FLICKERLESS                       0x39
#define TCM8210MD_FLICKERLESS_FLLSLIM               MAKE_64BIT_MASK(0, 4)    // Flickerless limit
#define TCM8210MD_FLICKERLESS_FLLSLIM_SHIFT         0
#define TCM8210MD_FLICKERLESS_FLLSMODE              MAKE_64BIT_MASK(4, 2)    // Flickerless mode
#define TCM8210MD_FLICKERLESS_FLLSMODE_SHIFT        4
#define TCM8210MD_FLICKERLESS_AGSLOW1               MAKE_64BIT_MASK(6, 2)
#define TCM8210MD_FLICKERLESS_AGSLOW1_SHIFT         6

/* Automatic flicker detection */
#define TCM8210MD_FLICKER_DETECT                    0x3A
#define TCM8210MD_FLICKER_DETECT_ACDETNC            MAKE_64BIT_MASK(0, 4)
#define TCM8210MD_FLICKER_DETECT_ACDETNC_SHIFT      0
#define TCM8210MD_FLICKER_DETECT_DETSEL             MAKE_64BIT_MASK(4, 4)
#define TCM8210MD_FLICKER_DETECT_DETSEL_SHIFT       4

/* Digital gain */
#define TCM8210MD_DIGITAL_GAIN                      0x3B
#define TCM8210MD_DIGITAL_GAIN_DG                   MAKE_64BIT_MASK(0, 6)    // Digital gain
#define TCM8210MD_DIGITAL_GAIN_DG_SHIFT             0
#define TCM8210MD_DIGITAL_GAIN_AGSLOW2              MAKE_64BIT_MASK(6, 2)
#define TCM8210MD_DIGITAL_GAIN_AGSLOW2_SHIFT        6

/* ALC highlight rejection level */
#define TCM8210MD_ALC_REJECT_LEVEL                  0x3C
#define TCM8210MD_ALC_REJECT_LEVEL_REJHLEV          MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_ALC_REJECT_LEVEL_REJHLEV_SHIFT    0

/* ALC speed and steps */
#define TCM8210MD_ALC_SPEED                         0x3D
#define TCM8210MD_ALC_SPEED_REJH                    MAKE_64BIT_MASK(0, 2)    // Highlight rejection
#define TCM8210MD_ALC_SPEED_REJH_SHIFT              0
#define TCM8210MD_ALC_SPEED_ALCSTEP                 MAKE_64BIT_MASK(2, 2)    // ALC step
#define TCM8210MD_ALC_SPEED_ALCSTEP_SHIFT           2
#define TCM8210MD_ALC_SPEED_ALCSPD                  MAKE_64BIT_MASK(4, 2)    // ALC speed
#define TCM8210MD_ALC_SPEED_ALCSPD_SHIFT            4
#define TCM8210MD_ALC_SPEED_FPSLNKSW                BIT(6)                   // Link the frame rate to the ALC
#define TCM8210MD_ALC_SPEED_FPSLNKSW_SHIFT          6
#define TCM8210MD_ALC_SPEED_ALCLOCK                 BIT(7)                   // Hold the ALC
#define TCM8210MD_ALC_SPEED_ALCLOCK_SHIFT           7

/* Electronic shutter limits */
#define TCM8210MD_SHUTTER_LIMIT                     0x3E
#define TCM8210MD_SHUTTER_LIMIT_ELSTART             MAKE_64BIT_MASK(0, 2)
#define TCM8210MD_SHUTTER_LIMIT_ELSTART_SHIFT       0
#define TCM8210MD_SHUTTER_LIMIT_ELSTEP              MAKE_64BIT_MASK(2, 2)
#define TCM8210MD_SHUTTER_LIMIT_ELSTEP_SHIFT        2
#define TCM8210MD_SHUTTER_LIMIT_SHESRSPD            MAKE_64BIT_MASK(4, 2)
#define TCM8210MD_SHUTTER_LIMIT_SHESRSPD_SHIFT      4
#define TCM8210MD_SHUTTER_LIMIT_ESLIMSEL            BIT(6)
#define TCM8210MD_SHUTTER_LIMIT_ESLIMSEL_SHIFT      6
#define TCM8210MD_SHUTTER_LIMIT_SHESRSW             BIT(7)
#define TCM8210MD_SHUTTER_LIMIT_SHESRSW_SHIFT       7
#define TCM8210MD_SHUTTER_LIMIT_SHESRSW_DISABLE     0x0
#define TCM8210MD_SHUTTER_LIMIT_SHESRSW_ENABLE      0x80

/* Minimum AGC gain */
#define TCM8210MD_GAIN_MIN                          0x3F
#define TCM8210MD_GAIN_MIN_AGMIN                    MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_GAIN_MIN_AGMIN_SHIFT              0

/* Colour matrix polarities */
#define TCM8210MD_MATRIX_POLARITY                   0x40
#define TCM8210MD_MATRIX_POLARITY_DINCKSW           BIT(0)
#define TCM8210MD_MATRIX_POLARITY_DINCKSW_SHIFT     0
#define TCM8210MD_MATRIX_POLARITY_CS3POL            BIT(4)
#define TCM8210MD_MATRIX_POLARITY_CS3POL_SHIFT      4
#define TCM8210MD_MATRIX_POLARITY_LI3POL            BIT(5)
#define TCM8210MD_MATRIX_POLARITY_LI3POL_SHIFT      5
#define TCM8210MD_MATRIX_POLARITY_CS1POL            BIT(6)
#define TCM8210MD_MATRIX_POLARITY_CS1POL_SHIFT      6
#define TCM8210MD_MATRIX_POLARITY_LI1POL            BIT(7)
#define TCM8210MD_MATRIX_POLARITY_LI1POL_SHIFT      7

/* JAM gain */
#define TCM8210MD_JAM                               0x41
#define TCM8210MD_JAM_JAMG                          MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_JAM_JAMG_SHIFT                    0
#define TCM8210MD_JAM_JAMP                          BIT(7)
#define TCM8210MD_JAM_JAMP_SHIFT                    7

/* White balance pre-gain, Gr */
#define TCM8210MD_PRE_GAIN_GR                       0x42
#define TCM8210MD_PRE_GAIN_GR_PREGRG                MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_PRE_GAIN_GR_PREGRG_SHIFT          0

/* White balance pre-gain, Gb */
#define TCM8210MD_PRE_GAIN_GB                       0x43
#define TCM8210MD_PRE_GAIN_GB_PREGBG                MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_PRE_GAIN_GB_PREGBG_SHIFT          0

/* White balance pre-gain, R */
#define TCM8210MD_PRE_GAIN_R                        0x44
#define TCM8210MD_PRE_GAIN_R_PRERG                  MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_PRE_GAIN_R_PRERG_SHIFT            0

/* White balance pre-gain, B */
#define TCM8210MD_PRE_GAIN_B                        0x45
#define TCM8210MD_PRE_GAIN_B_PREBG                  MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_PRE_GAIN_B_PREBG_SHIFT            0

/* No fields */
#define TCM8210MD_UNK46                             0x46

/* Colour masking coefficient B-R */
#define TCM8210MD_MASK_BR                           0x47
#define TCM8210MD_MASK_BR_MSKBR                     MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_MASK_BR_MSKBR_SHIFT               0

/* Colour masking coefficient G-R */
#define TCM8210MD_MASK_GR                           0x48
#define TCM8210MD_MASK_GR_MSKGR                     MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_MASK_GR_MSKGR_SHIFT               0

/* Colour masking coefficient R-B */
#define TCM8210MD_MASK_RB                           0x49
#define TCM8210MD_MASK_RB_MSKRB                     MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_MASK_RB_MSKRB_SHIFT               0

/* Colour masking coefficient G-B */
#define TCM8210MD_MASK_GB                           0x4A
#define TCM8210MD_MASK_GB_MSKGB                     MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_MASK_GB_MSKGB_SHIFT               0

/* Colour masking coefficient R-G */
#define TCM8210MD_MASK_RG                           0x4B
#define TCM8210MD_MASK_RG_MSKRG                     MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_MASK_RG_MSKRG_SHIFT               0

/* Colour masking coefficient B-G */
#define TCM8210MD_MASK_BG                           0x4C
#define TCM8210MD_MASK_BG_MSKBG                     MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_MASK_BG_MSKBG_SHIFT               0

/* Edge enhancement coring level */
#define TCM8210MD_DETAIL_CORE_LEVEL                 0x4D
#define TCM8210MD_DETAIL_CORE_LEVEL_DTCYLV          MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_DETAIL_CORE_LEVEL_DTCYLV_SHIFT    0
#define TCM8210MD_DETAIL_CORE_LEVEL_VDTCSW          BIT(6)
#define TCM8210MD_DETAIL_CORE_LEVEL_VDTCSW_SHIFT    6
#define TCM8210MD_DETAIL_CORE_LEVEL_HDTCSW          BIT(7)
#define TCM8210MD_DETAIL_CORE_LEVEL_HDTCSW_SHIFT    7

/* Edge enhancement gain */
#define TCM8210MD_DETAIL_GAIN                       0x4E
#define TCM8210MD_DETAIL_GAIN_DTCGAIN               MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_DETAIL_GAIN_DTCGAIN_SHIFT         0
#define TCM8210MD_DETAIL_GAIN_VDTPSW                BIT(6)
#define TCM8210MD_DETAIL_GAIN_VDTPSW_SHIFT          6
#define TCM8210MD_DETAIL_GAIN_HDTPSW                BIT(7)
#define TCM8210MD_DETAIL_GAIN_HDTPSW_SHIFT          7

/* Edge enhancement limit */
#define TCM8210MD_DETAIL_LIMIT                      0x4F
#define TCM8210MD_DETAIL_LIMIT_DTLYLIM              MAKE_64BIT_MASK(0, 4)
#define TCM8210MD_DETAIL_LIMIT_DTLYLIM_SHIFT        0
#define TCM8210MD_DETAIL_LIMIT_DTLLIMSW             BIT(4)
#define TCM8210MD_DETAIL_LIMIT_DTLLIMSW_SHIFT       4
#define TCM8210MD_DETAIL_LIMIT_CS12POL              BIT(6)
#define TCM8210MD_DETAIL_LIMIT_CS12POL_SHIFT        6
#define TCM8210MD_DETAIL_LIMIT_LI12POL              BIT(7)
#define TCM8210MD_DETAIL_LIMIT_LI12POL_SHIFT        7

/* Luminance low clip */
#define TCM8210MD_Y_CUT_LOW                         0x50
#define TCM8210MD_Y_CUT_LOW_YLCUTL                  MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_Y_CUT_LOW_YLCUTL_SHIFT            0
#define TCM8210MD_Y_CUT_LOW_YLCUTLMSK               BIT(7)
#define TCM8210MD_Y_CUT_LOW_YLCUTLMSK_SHIFT         7

/* Luminance high clip */
#define TCM8210MD_Y_CUT_HIGH                        0x51
#define TCM8210MD_Y_CUT_HIGH_YLCUTH                 MAKE_64BIT_MASK(0, 6)
#define TCM8210MD_Y_CUT_HIGH_YLCUTH_SHIFT           0
#define TCM8210MD_Y_CUT_HIGH_YLCUTHMSK              BIT(7)
#define TCM8210MD_Y_CUT_HIGH_YLCUTHMSK_SHIFT        7

/* Chroma UVSKNC */
#define TCM8210MD_UV_SKNC                           0x52
#define TCM8210MD_UV_SKNC_UVSKNC                    MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_UV_SKNC_UVSKNC_SHIFT              0

/* Chroma UVLJ */
#define TCM8210MD_UV_LJ                             0x53
#define TCM8210MD_UV_LJ_UVLJ                        MAKE_64BIT_MASK(0, 7)
#define TCM8210MD_UV_LJ_UVLJ_SHIFT                  0

/* AWB gain lower limit */
#define TCM8210MD_AWB_GAIN_MIN                      0x54
#define TCM8210MD_AWB_GAIN_MIN_WBGMIN               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_AWB_GAIN_MIN_WBGMIN_SHIFT         0

/* AWB gain upper limit */
#define TCM8210MD_AWB_GAIN_MAX                      0x55
#define TCM8210MD_AWB_GAIN_MAX_WBGMAX               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_AWB_GAIN_MAX_WBGMAX_SHIFT         0

/* AWB control */
#define TCM8210MD_AWB_MODE                          0x56
#define TCM8210MD_AWB_MODE_WBSPDUP                  MAKE_64BIT_MASK(0, 2)
#define TCM8210MD_AWB_MODE_WBSPDUP_SHIFT            0
#define TCM8210MD_AWB_MODE_WB2IM                    BIT(2)
#define TCM8210MD_AWB_MODE_WB2IM_SHIFT              2
#define TCM8210MD_AWB_MODE_WBNOLJSC                 BIT(3)
#define TCM8210MD_AWB_MODE_WBNOLJSC_SHIFT           3
#define TCM8210MD_AWB_MODE_WBNOLJ                   MAKE_64BIT_MASK(4, 2)
#define TCM8210MD_AWB_MODE_WBNOLJ_SHIFT             4
#define TCM8210MD_AWB_MODE_WBDIVCLP                 BIT(6)
#define TCM8210MD_AWB_MODE_WBDIVCLP_SHIFT           6
#define TCM8210MD_AWB_MODE_AWBCSPOLE                BIT(7)
#define TCM8210MD_AWB_MODE_AWBCSPOLE_SHIFT          7

/* AWB division */
#define TCM8210MD_AWB_DIV                           0x57
#define TCM8210MD_AWB_DIV_WBDIVSC                   MAKE_64BIT_MASK(0, 3)
#define TCM8210MD_AWB_DIV_WBDIVSC_SHIFT             0

/* AWB area and lock */
#define TCM8210MD_AWB_AREA                          0x58
#define TCM8210MD_AWB_AREA_WB2SP                    MAKE_64BIT_MASK(0, 4)
#define TCM8210MD_AWB_AREA_WB2SP_SHIFT              0
#define TCM8210MD_AWB_AREA_WBLOCK                   BIT(4)
#define TCM8210MD_AWB_AREA_WBLOCK_SHIFT             4
#define TCM8210MD_AWB_AREA_ALLAREA                  BIT(5)
#define TCM8210MD_AWB_AREA_ALLAREA_SHIFT            5

/* Automatic blemish correction */
#define TCM8210MD_BLEMISH                           0x59
#define TCM8210MD_BLEMISH_ABCSW                     MAKE_64BIT_MASK(0, 2)
#define TCM8210MD_BLEMISH_ABCSW_SHIFT               0
#define TCM8210MD_BLEMISH_PBRDSW                    BIT(4)
#define TCM8210MD_BLEMISH_PBRDSW_SHIFT              4
#define TCM8210MD_BLEMISH_KIZUSW                    BIT(5)                   // Blemish correction
#define TCM8210MD_BLEMISH_KIZUSW_SHIFT              5
#define TCM8210MD_BLEMISH_KIZUSW_OFF                0x0
#define TCM8210MD_BLEMISH_KIZUSW_ON                 0x20

/* Blemish correction level PBDLV */
#define TCM8210MD_BLEMISH_DLV                       0x5A
#define TCM8210MD_BLEMISH_DLV_PBDLV                 MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_BLEMISH_DLV_PBDLV_SHIFT           0

/* Blemish correction level PBC1LV */
#define TCM8210MD_BLEMISH_C1LV                      0x5B
#define TCM8210MD_BLEMISH_C1LV_PBC1LV               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_BLEMISH_C1LV_PBC1LV_SHIFT         0

/* Blemish correction level PBC2LV */
#define TCM8210MD_BLEMISH_C2LV                      0x5C
#define TCM8210MD_BLEMISH_C2LV_PBC2LV               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_BLEMISH_C2LV_PBC2LV_SHIFT         0

/* Blemish correction level PBC3LV */
#define TCM8210MD_BLEMISH_C3LV                      0x5D
#define TCM8210MD_BLEMISH_C3LV_PBC3LV               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_BLEMISH_C3LV_PBC3LV_SHIFT         0

/* Blemish correction level PBC4LV */
#define TCM8210MD_BLEMISH_C4LV                      0x5E
#define TCM8210MD_BLEMISH_C4LV_PBC4LV               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_BLEMISH_C4LV_PBC4LV_SHIFT         0

/* Blemish correction level PBC5LV */
#define TCM8210MD_BLEMISH_C5LV                      0x5F
#define TCM8210MD_BLEMISH_C5LV_PBC5LV               MAKE_64BIT_MASK(0, 8)
#define TCM8210MD_BLEMISH_C5LV_PBC5LV_SHIFT         0

extern const DebugRegs tcm8210md_debug_regs;
