#include "hw/arm/pmb887x/gen/cpu_modules.h"

#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/dsp.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#include "hw/core/hw-error.h"

static const pmb887x_cpu_module_t pmb8878_modules[] = {
	{"SSC",		0x00004531,	PMB8878_SSC_BASE,		"ifx-ssc",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"USB",		0xF047C012,	PMB8878_USB_BASE,		"ifx-usb",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"VIC",		0x0031C011,	PMB8878_VIC_BASE,		"ifx-vic",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"DMAC",	0x0A141080,	PMB8878_DMAC_BASE,		"pl080-dmac",	"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"SCU",		0xF040C012,	PMB8878_SCU_BASE,		"ifx-scu-v2",	"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"CGU",		0x00000001,	PMB8878_CGU_BASE,		"ifx-cgu",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"SCCU",	0x00000002,	PMB8878_SCCU_BASE,		"ifx-sccu",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"RTC",		0xF049C011,	PMB8878_RTC_BASE,		"ifx-rtc",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"ADC",		0xF024C010,	PMB8878_ADC_BASE,		"ifx-adc",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"DSP",		0xF022C010,	PMB8878_DSP_BASE,		"ifx-dsp",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"TPU",		0xF021C000,	PMB8878_TPU_BASE,		"ifx-tpu",		"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
	{"MMICIF",	0xF053C012,	PMB8878_MMICIF_BASE,	"ifx-mmicif",	"",	"",	NULL,	0,	NULL,	0,	NULL,	0},
};

static const pmb887x_cpu_t pmb8878_cpu = {
	.modules = pmb8878_modules,
	.modules_count = ARRAY_SIZE(pmb8878_modules),
	.dedicated_pins = NULL,
	.dedicated_pins_count = 0,
	.gpio_reset = NULL,
	.gpio_reset_count = 0,
	.dsp_config = NULL,
};

static const IfxDspPeripheralConfig pmb8876_dsp_peripherals[] = {
	{
		.name = "INT",
		.type = IFX_DSP_PERIPHERAL_INTERRUPT,
		.base = 0xDE00,
		.size = 0x0016,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_interrupt_debug_regs,
	},
	{
		.name = "CIPH",
		.type = IFX_DSP_PERIPHERAL_CIPHER,
		.base = 0xDE20,
		.size = 0x0010,
		.ram_base = PMB8876_TEAK_CIPHER_RAM_BASE,
		.ram_size = PMB8876_TEAK_CIPHER_RAM_SIZE,
		.regs = &ifx_dsp_cipher_debug_regs,
	},
	{
		.name = "TMR1",
		.type = IFX_DSP_PERIPHERAL_TIMER1,
		.base = 0xDE30,
		.size = 0x0004,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_timer1_debug_regs,
	},
	{
		.name = "TMR2",
		.type = IFX_DSP_PERIPHERAL_TIMER2,
		.base = 0xDE34,
		.size = 0x0003,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_timer2_debug_regs,
	},
	{
		.name = "EQ",
		.type = IFX_DSP_PERIPHERAL_EQUALIZER,
		.base = 0xDE40,
		.size = 0x0007,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_equalizer_debug_regs,
	},
	{
		.name = "CHDEC",
		.type = IFX_DSP_PERIPHERAL_CHANNEL_DECODER,
		.base = 0xDE50,
		.size = 0x0010,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_channel_decoder_debug_regs,
	},
	{
		.name = "AFE",
		.type = IFX_DSP_PERIPHERAL_AFE,
		.version = 2,
		.base = 0xDE70,
		.size = 0x0007,
		.ram_base = PMB8876_TEAK_AFE_RAM_BASE,
		.ram_size = PMB8876_TEAK_AFE_RAM_SIZE,
		.regs = &ifx_dsp_afev2_debug_regs,
	},
	{
		.name = "BB",
		.type = IFX_DSP_PERIPHERAL_BASEBAND,
		.base = 0xDE80,
		.size = 0x000D,
		.ram_base = PMB8876_TEAK_DEMODULATOR_RAM_BASE,
		.ram_size = PMB8876_TEAK_DEMODULATOR_RAM_SIZE,
		.regs = &ifx_dsp_baseband_debug_regs,
	},
	{
		.name = "MCS",
		.type = IFX_DSP_PERIPHERAL_MCS,
		.base = 0xDE90,
		.size = 0x0006,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_mcs_debug_regs,
	},
	{
		.name = "DSP",
		.type = IFX_DSP_PERIPHERAL_DSP,
		.base = 0xDEA0,
		.size = 0x0009,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_dsp_8876_debug_regs,
	},
	{
		.name = "MOD",
		.type = IFX_DSP_PERIPHERAL_MODULATOR,
		.base = 0xDEB0,
		.size = 0x000B,
		.ram_base = PMB8876_TEAK_MODULATOR_RAM_BASE,
		.ram_size = PMB8876_TEAK_MODULATOR_RAM_SIZE,
		.regs = &ifx_dsp_modulator_debug_regs,
	},
	{
		.name = "SSC",
		.type = IFX_DSP_PERIPHERAL_SSC,
		.base = 0xDEC0,
		.size = 0x0009,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_ssc_debug_regs,
	},
	{
		.name = "I2S1",
		.type = IFX_DSP_PERIPHERAL_I2S,
		.base = 0xDED0,
		.size = 0x000B,
		.ram_base = PMB8876_TEAK_I2S1_RAM_BASE,
		.ram_size = PMB8876_TEAK_I2S1_RAM_SIZE,
		.regs = &ifx_dsp_i2s_debug_regs,
	},
	{
		.name = "I2S2",
		.type = IFX_DSP_PERIPHERAL_I2S,
		.base = 0xDEE0,
		.size = 0x000B,
		.ram_base = PMB8876_TEAK_I2S2_RAM_BASE,
		.ram_size = PMB8876_TEAK_I2S2_RAM_SIZE,
		.regs = &ifx_dsp_i2s_debug_regs,
	},
	{
		.name = "I2S3",
		.type = IFX_DSP_PERIPHERAL_I2S_TX,
		.base = 0xDEF0,
		.size = 0x000B,
		.ram_base = PMB8876_TEAK_I2S3_RAM_BASE,
		.ram_size = PMB8876_TEAK_I2S3_RAM_SIZE,
		.regs = &ifx_dsp_i2s_tx_debug_regs,
	},
};

static const IfxDspConfig pmb8876_dsp_config = {
	.name = "pmb8876",
	.default_rom_version = 0x0801,
	.hardware_version = 0xE101,
	.page_field_mask = 0x0003,
	.program_page_shift = 2,
	.program_rom_base = PMB8876_TEAK_PROM_FIXED_BASE,
	.program_bank_base = PMB8876_TEAK_PROM_PAGE0_BASE,
	.program_bank_count = 4,
	.data_rom_base = PMB8876_TEAK_DROM_PAGE0_BASE,
	.data_bank_base = PMB8876_TEAK_DROM_PAGE0_BASE,
	.data_bank_count = 4,
	.shared_base = PMB8876_TEAK_SHARED_RAM_BASE,
	.shared_size = PMB8876_TEAK_SHARED_RAM_SIZE,
	.y_space_base = PMB8876_TEAK_YRAM_BASE,
	.mmio_base = PMB8876_TEAK_INT_BASE,
	.mmio_size = 0x0100,
	.peripherals = pmb8876_dsp_peripherals,
	.peripheral_count = ARRAY_SIZE(pmb8876_dsp_peripherals),
};

static const int pmb8876_usart0_irqs[] = {
	PMB8876_USART0_TX_IRQ,
	PMB8876_USART0_TBUF_IRQ,
	PMB8876_USART0_RX_IRQ,
	PMB8876_USART0_ERR_IRQ,
	PMB8876_USART0_ABSTART_IRQ,
	PMB8876_USART0_ABDET_IRQ,
	PMB8876_USART0_CTS_IRQ,
	PMB8876_USART0_TMO_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_usart0_gpios[] = {
	{"RXD",	PMB8876_GPIO_USART0_RXD,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"TXD",	PMB8876_GPIO_USART0_TXD,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"RTS",	PMB8876_GPIO_USART0_RTS,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CTS",	PMB8876_GPIO_USART0_CTS,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_dma_t pmb8876_usart0_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	0,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	1,	0},
};

static const int pmb8876_ssc_irqs[] = {
	PMB8876_SSC_TX_IRQ,
	PMB8876_SSC_RX_IRQ,
	PMB8876_SSC_ERR_IRQ,
	PMB8876_SSC_TMO_IRQ
};

static const pmb887x_cpu_module_dma_t pmb8876_ssc_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	2,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	3,	0},
};

static const int pmb8876_sim_irqs[] = {
	PMB8876_SIM_ERR_IRQ,
	PMB8876_SIM_IN_IRQ,
	PMB8876_SIM_OK_IRQ
};

static const pmb887x_cpu_module_dma_t pmb8876_sim_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	8,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	8,	0},
};

static const int pmb8876_usart1_irqs[] = {
	PMB8876_USART1_TX_IRQ,
	PMB8876_USART1_TBUF_IRQ,
	PMB8876_USART1_RX_IRQ,
	PMB8876_USART1_ERR_IRQ,
	PMB8876_USART1_ABSTART_IRQ,
	PMB8876_USART1_ABDET_IRQ,
	PMB8876_USART1_CTS_IRQ,
	PMB8876_USART1_TMO_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_usart1_gpios[] = {
	{"RXD",	PMB8876_GPIO_USART1_RXD,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"TXD",	PMB8876_GPIO_USART1_TXD,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"RTS",	PMB8876_GPIO_USART1_RTS,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CTS",	PMB8876_GPIO_USART1_CTS,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"TXD",	PMB8876_GPIO_IRDA_TX,		2,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_dma_t pmb8876_usart1_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	6,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	7,	0},
};

static const int pmb8876_usb_irqs[] = {
	PMB8876_USB_IRQ
};

static const pmb887x_cpu_module_dma_t pmb8876_usb_dma[] = {
	{"EP1",	PMB887X_DMAC_BUS_AHB1,	9,	0},
	{"EP2",	PMB887X_DMAC_BUS_AHB1,	10,	0},
	{"EP3",	PMB887X_DMAC_BUS_AHB1,	11,	0},
	{"EP4",	PMB887X_DMAC_BUS_AHB1,	12,	0},
};

static const int pmb8876_dmac_irqs[] = {
	PMB8876_DMAC_ERR_IRQ,
	PMB8876_DMAC_CH0_IRQ,
	PMB8876_DMAC_CH1_IRQ,
	PMB8876_DMAC_CH2_IRQ,
	PMB8876_DMAC_CH3_IRQ,
	PMB8876_DMAC_CH4_IRQ,
	PMB8876_DMAC_CH5_IRQ,
	PMB8876_DMAC_CH6_IRQ,
	PMB8876_DMAC_CH7_IRQ
};

static const int pmb8876_capcom0_irqs[] = {
	PMB8876_CAPCOM0_T0_IRQ,
	PMB8876_CAPCOM0_T1_IRQ,
	PMB8876_CAPCOM0_CC0_IRQ,
	PMB8876_CAPCOM0_CC1_IRQ,
	PMB8876_CAPCOM0_CC2_IRQ,
	PMB8876_CAPCOM0_CC3_IRQ,
	PMB8876_CAPCOM0_CC4_IRQ,
	PMB8876_CAPCOM0_CC5_IRQ,
	PMB8876_CAPCOM0_CC6_IRQ,
	PMB8876_CAPCOM0_CC7_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_capcom0_gpios[] = {
	{"CC6",	PMB8876_GPIO_USART0_RTS,	2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC7",	PMB8876_GPIO_T_OUT8,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC5",	PMB8876_GPIO_CLKOUT0,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC4",	PMB8876_GPIO_DSPIN1,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC1",	PMB8876_GPIO_FCDP_RB,		3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const int pmb8876_capcom1_irqs[] = {
	PMB8876_CAPCOM1_T0_IRQ,
	PMB8876_CAPCOM1_T1_IRQ,
	PMB8876_CAPCOM1_CC0_IRQ,
	PMB8876_CAPCOM1_CC1_IRQ,
	PMB8876_CAPCOM1_CC2_IRQ,
	PMB8876_CAPCOM1_CC3_IRQ,
	PMB8876_CAPCOM1_CC4_IRQ,
	PMB8876_CAPCOM1_CC5_IRQ,
	PMB8876_CAPCOM1_CC6_IRQ,
	PMB8876_CAPCOM1_CC7_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_capcom1_gpios[] = {
	{"CC2",	PMB8876_GPIO_USART0_CTS,	2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC6",	PMB8876_GPIO_DSPOUT0,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC5",	PMB8876_GPIO_RF_STR1,		2,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CC3",	PMB8876_GPIO_CIF_RESET,		1,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_gpio_t pmb8876_gpio_gpios[] = {
	{"MON3",	PMB8876_GPIO_KP_IN3,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON4",	PMB8876_GPIO_KP_OUT0,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON3",	PMB8876_GPIO_USART0_RTS,	3,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON3",	PMB8876_GPIO_SSC1_SCLK,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON4",	PMB8876_GPIO_SSC1_MRST,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON3",	PMB8876_GPIO_I2S1_WA0,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON3",	PMB8876_GPIO_MMCI_DAT2,		2,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON4",	PMB8876_GPIO_MMCI_DAT3,		2,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON4",	PMB8876_GPIO_T_OUT10,		3,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON3",	PMB8876_GPIO_T_OUT11,		2,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON4",	PMB8876_GPIO_T_OUT12,		2,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON3",	PMB8876_GPIO_CIF_D0,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MON4",	PMB8876_GPIO_CIF_D1,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const int pmb8876_scu_irqs[] = {
	PMB8876_SCU_EXTI0_IRQ,
	PMB8876_SCU_EXTI1_IRQ,
	PMB8876_SCU_EXTI2_IRQ,
	PMB8876_SCU_EXTI3_IRQ,
	PMB8876_SCU_EXTI4_IRQ,
	PMB8876_SCU_EXTI5_IRQ,
	PMB8876_SCU_EXTI6_IRQ,
	PMB8876_SCU_EXTI7_IRQ,
	PMB8876_SCU_PM_INT_IRQ,
	PMB8876_SCU_DSP0_IRQ,
	PMB8876_SCU_DSP1_IRQ,
	PMB8876_SCU_DSP2_IRQ,
	PMB8876_SCU_DSP3_IRQ,
	PMB8876_SCU_UNK0_IRQ,
	PMB8876_SCU_UNK1_IRQ,
	PMB8876_SCU_UNK2_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_scu_gpios[] = {
	{"EXTI0",	PMB8876_GPIO_KP_IN0,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI1",	PMB8876_GPIO_KP_OUT0,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI2",	PMB8876_GPIO_USART0_RXD,	3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI3",	PMB8876_GPIO_USART1_RXD,	3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI0",	PMB8876_GPIO_USART1_RTS,	3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI6",	PMB8876_GPIO_I2C_SCL,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI2",	PMB8876_GPIO_I2C_SDA,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI3",	PMB8876_GPIO_I2S2_CLK0,		3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI1",	PMB8876_GPIO_MMCI_DAT1,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI5",	PMB8876_GPIO_T_OUT1,		4,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI6",	PMB8876_GPIO_T_OUT4,		4,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI5",	PMB8876_GPIO_T_OUT7,		4,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI7",	PMB8876_GPIO_T_OUT8,		4,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI4",	PMB8876_GPIO_RF_STR0,		1,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI4",	PMB8876_GPIO_CLKOUT0,		3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI4",	PMB8876_GPIO_DIF_RD,		1,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI7",	PMB8876_GPIO_DIF_HD,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI6",	PMB8876_GPIO_DIF_RESET2,	2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI5",	PMB8876_GPIO_USIF_RXD_MRST,	1,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const int pmb8876_cgu_irqs[] = {
	PMB8876_CGU_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_cgu_gpios[] = {
	{"CLK32",	PMB8876_GPIO_DSPIN0,	1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CLKOUT2",	PMB8876_GPIO_CLKOUT2,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const int pmb8876_sccu_irqs[] = {
	PMB8876_SCCU_WAKE_IRQ
};

static const int pmb8876_rtc_irqs[] = {
	PMB8876_RTC_IRQ
};

static const int pmb8876_gptu0_irqs[] = {
	PMB8876_GPTU0_SRC7_IRQ,
	PMB8876_GPTU0_SRC6_IRQ,
	PMB8876_GPTU0_SRC5_IRQ,
	PMB8876_GPTU0_SRC4_IRQ,
	PMB8876_GPTU0_SRC3_IRQ,
	PMB8876_GPTU0_SRC2_IRQ,
	PMB8876_GPTU0_SRC1_IRQ,
	PMB8876_GPTU0_SRC0_IRQ
};

static const int pmb8876_gptu1_irqs[] = {
	PMB8876_GPTU1_SRC7_IRQ,
	PMB8876_GPTU1_SRC6_IRQ,
	PMB8876_GPTU1_SRC5_IRQ,
	PMB8876_GPTU1_SRC4_IRQ,
	PMB8876_GPTU1_SRC3_IRQ,
	PMB8876_GPTU1_SRC2_IRQ,
	PMB8876_GPTU1_SRC1_IRQ,
	PMB8876_GPTU1_SRC0_IRQ
};

static const int pmb8876_adc_irqs[] = {
	PMB8876_ADC_INT0_IRQ,
	PMB8876_ADC_INT1_IRQ
};

static const int pmb8876_keypad_irqs[] = {
	PMB8876_KEYPAD_INT0_IRQ,
	PMB8876_KEYPAD_INT1_IRQ,
	PMB8876_KEYPAD_INT2_IRQ,
	PMB8876_KEYPAD_INT3_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_keypad_gpios[] = {
	{"IN0",		PMB8876_GPIO_KP_IN0,		0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN1",		PMB8876_GPIO_KP_IN1,		0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN2",		PMB8876_GPIO_KP_IN2,		0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN3",		PMB8876_GPIO_KP_IN3,		0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN4",		PMB8876_GPIO_KP_IN4,		0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"OUT7",	PMB8876_GPIO_KP_IN4,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"IN5",		PMB8876_GPIO_KP_IN5,		0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"OUT6",	PMB8876_GPIO_KP_IN5,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"IN6",		PMB8876_GPIO_KP_IN6,		0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"OUT5",	PMB8876_GPIO_KP_IN6,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"OUT0",	PMB8876_GPIO_KP_OUT0,		0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"OUT1",	PMB8876_GPIO_KP_OUT1,		0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"OUT2",	PMB8876_GPIO_KP_OUT2,		0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"OUT3",	PMB8876_GPIO_KP_OUT3,		0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"IN4",		PMB8876_GPIO_SSC1_SCLK,		3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN5",		PMB8876_GPIO_SSC1_MRST,		3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN6",		PMB8876_GPIO_I2S2_CLK0,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN7",		PMB8876_GPIO_T_OUT6,		4,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"OUT4",	PMB8876_GPIO_T_OUT7,		1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"IN4",		PMB8876_GPIO_T_OUT9,		4,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN6",		PMB8876_GPIO_T_OUT11,		4,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN4",		PMB8876_GPIO_DIF_CS2,		1,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN6",		PMB8876_GPIO_DIF_VD,		1,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN5",		PMB8876_GPIO_DIF_RESET2,	1,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
};

static const pmb887x_cpu_module_gpio_t pmb8876_dsp_gpios[] = {
	{"DSPOUT0",		PMB8876_GPIO_DSPOUT0,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S2_CLK0",	PMB8876_GPIO_I2S2_CLK0,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S2_RX",		PMB8876_GPIO_I2S2_RX,	0,	PMB887X_GPIO_DIR_IN,						IFX_GPIO_PULL_NONE},
	{"I2S2_TX",		PMB8876_GPIO_I2S2_TX,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S2_WA0",	PMB8876_GPIO_I2S2_WA0,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S1_CLK0",	PMB8876_GPIO_I2S1_CLK0,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S1_RX",		PMB8876_GPIO_I2S1_RX,	0,	PMB887X_GPIO_DIR_IN,						IFX_GPIO_PULL_NONE},
	{"I2S1_TX",		PMB8876_GPIO_I2S1_TX,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S1_WA0",	PMB8876_GPIO_I2S1_WA0,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"DSPIN0",		PMB8876_GPIO_DSPIN0,	0,	PMB887X_GPIO_DIR_IN,						IFX_GPIO_PULL_NONE},
	{"DSPOUT1",		PMB8876_GPIO_DSPOUT1,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"DSPIN1",		PMB8876_GPIO_DSPIN1,	0,	PMB887X_GPIO_DIR_IN,						IFX_GPIO_PULL_NONE},
	{"I2S2_CLK1",	PMB8876_GPIO_I2S2_CLK1,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S2_WA1",	PMB8876_GPIO_I2S2_WA1,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
};

static const int pmb8876_gprscu_irqs[] = {
	PMB8876_GPRSCU_INT0_IRQ,
	PMB8876_GPRSCU_INT1_IRQ
};

static const int pmb8876_tpu_irqs[] = {
	PMB8876_TPU_INT_GP0_IRQ,
	PMB8876_TPU_INT_GP1_IRQ,
	PMB8876_TPU_INT_GP2_IRQ,
	PMB8876_TPU_INT_GP3_IRQ,
	PMB8876_TPU_INT_GP4_IRQ,
	PMB8876_TPU_INT_GP5_IRQ,
	PMB8876_TPU_INT0_IRQ,
	PMB8876_TPU_INT1_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_tpu_gpios[] = {
	{"RFSTR0",	PMB8876_GPIO_RF_STR0,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const int pmb8876_cif_irqs[] = {
	PMB8876_CIF_MBL_IRQ,
	PMB8876_CIF_FRAME_IRQ,
	PMB8876_CIF_ERR_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_cif_gpios[] = {
	{"D0",		PMB8876_GPIO_CIF_D0,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"D1",		PMB8876_GPIO_CIF_D1,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"D2",		PMB8876_GPIO_CIF_D2,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"D3",		PMB8876_GPIO_CIF_D3,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"D4",		PMB8876_GPIO_CIF_D4,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"D5",		PMB8876_GPIO_CIF_D5,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"D6",		PMB8876_GPIO_CIF_D6,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"D7",		PMB8876_GPIO_CIF_D7,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"PCLK",	PMB8876_GPIO_CIF_PCLK,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"HSYNC",	PMB8876_GPIO_CIF_HSYNC,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"VSYNC",	PMB8876_GPIO_CIF_VSYNC,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const int pmb8876_dif_irqs[] = {
	PMB8876_DIF_RX_SINGLE_IRQ,
	PMB8876_DIF_RX_BURST_IRQ,
	PMB8876_DIF_TX_IRQ,
	PMB8876_DIF_ERR_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_dif_gpios[] = {
	{"D2",	PMB8876_GPIO_DIF_D2,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"D0",	PMB8876_GPIO_DIF_D0,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CD",	PMB8876_GPIO_DIF_CD,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"CS1",	PMB8876_GPIO_DIF_CS1,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"D1",	PMB8876_GPIO_DIF_D1,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"D3",	PMB8876_GPIO_DIF_D3,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"D4",	PMB8876_GPIO_DIF_D4,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"D5",	PMB8876_GPIO_DIF_D5,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"D6",	PMB8876_GPIO_DIF_D6,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"D7",	PMB8876_GPIO_DIF_D7,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CS2",	PMB8876_GPIO_DIF_CS2,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"WR",	PMB8876_GPIO_DIF_WR,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"RD",	PMB8876_GPIO_DIF_RD,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_dma_t pmb8876_dif_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB2,	4,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB2,	5,	0},
};

static const pmb887x_cpu_module_gpio_t pmb8876_mmci_gpios[] = {
	{"CLK",		PMB8876_GPIO_USART0_RXD,	4,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"CMD",		PMB8876_GPIO_USART0_TXD,	4,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"DAT0",	PMB8876_GPIO_USART0_RTS,	4,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"DAT1",	PMB8876_GPIO_MMCI_DAT1,		0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CLK",		PMB8876_GPIO_MMCI_DAT1,		5,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"DAT2",	PMB8876_GPIO_MMCI_DAT2,		0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"DAT0",	PMB8876_GPIO_MMCI_DAT2,		5,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"DAT3",	PMB8876_GPIO_MMCI_DAT3,		0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CMD",		PMB8876_GPIO_MMCI_DAT3,		5,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"CMD",		PMB8876_GPIO_MMCI_CMD,		0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"DAT0",	PMB8876_GPIO_MMCI_DAT0,		0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CLK",		PMB8876_GPIO_MMCI_CLK,		0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const int pmb8876_mci_irqs[] = {
	PMB8876_MCI_INTR0_IRQ,
	PMB8876_MCI_INTR1_IRQ
};

static const pmb887x_cpu_module_dma_t pmb8876_mci_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB2,	13,	1},
	{"RX",	PMB887X_DMAC_BUS_AHB2,	6,	1},
};

static const int pmb8876_usif_irqs[] = {
	PMB8876_USIF_RX_SINGLE_IRQ,
	PMB8876_USIF_RX_BURST_IRQ,
	PMB8876_USIF_TX_IRQ,
	PMB8876_USIF_AB_IRQ,
	PMB8876_USIF_ERR_IRQ,
	PMB8876_USIF_PIRQ_IRQ
};

static const pmb887x_cpu_module_dma_t pmb8876_usif_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB2,	10,	1},
	{"RX",	PMB887X_DMAC_BUS_AHB2,	5,	1},
};

static const int pmb8876_i2c_irqs[] = {
	PMB8876_I2C_SINGLE_REQ_IRQ,
	PMB8876_I2C_BURST_REQ_IRQ,
	PMB8876_I2C_ERROR_IRQ,
	PMB8876_I2C_PROTOCOL_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8876_i2c_gpios[] = {
	{"SCL",	PMB8876_GPIO_I2C_SCL,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"SDA",	PMB8876_GPIO_I2C_SDA,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"SDA",	PMB8876_GPIO_T_OUT9,	1,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"SCL",	PMB8876_GPIO_T_OUT11,	3,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_dma_t pmb8876_i2c_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB2,	9,	1},
	{"RX",	PMB887X_DMAC_BUS_AHB2,	9,	1},
};

static const pmb887x_cpu_module_t pmb8876_modules[] = {
	{"EBU",		0x0014C005,	PMB8876_EBU_BASE,		"ifx-ebu",		"FSYS",		"",			NULL,					0,									NULL,					0,									NULL,				0},
	{"USART0",	0x000044F1,	PMB8876_USART0_BASE,	"ifx-usart",	"FPI1",		"FPI1",		pmb8876_usart0_irqs,	ARRAY_SIZE(pmb8876_usart0_irqs),	pmb8876_usart0_gpios,	ARRAY_SIZE(pmb8876_usart0_gpios),	pmb8876_usart0_dma,	ARRAY_SIZE(pmb8876_usart0_dma)},
	{"SSC",		0x00004531,	PMB8876_SSC_BASE,		"ifx-ssc",		"FPI1",		"FPI1",		pmb8876_ssc_irqs,		ARRAY_SIZE(pmb8876_ssc_irqs),		NULL,					0,									pmb8876_ssc_dma,	ARRAY_SIZE(pmb8876_ssc_dma)},
	{"SIM",		0xF000C032,	PMB8876_SIM_BASE,		"ifx-sim",		"FPI1",		"FPI1",		pmb8876_sim_irqs,		ARRAY_SIZE(pmb8876_sim_irqs),		NULL,					0,									pmb8876_sim_dma,	ARRAY_SIZE(pmb8876_sim_dma)},
	{"USART1",	0x000044F1,	PMB8876_USART1_BASE,	"ifx-usart",	"FPI1",		"FPI1",		pmb8876_usart1_irqs,	ARRAY_SIZE(pmb8876_usart1_irqs),	pmb8876_usart1_gpios,	ARRAY_SIZE(pmb8876_usart1_gpios),	pmb8876_usart1_dma,	ARRAY_SIZE(pmb8876_usart1_dma)},
	{"USB",		0xF047C012,	PMB8876_USB_BASE,		"ifx-usb",		"CLK48M",	"FPI1",		pmb8876_usb_irqs,		ARRAY_SIZE(pmb8876_usb_irqs),		NULL,					0,									pmb8876_usb_dma,	ARRAY_SIZE(pmb8876_usb_dma)},
	{"VIC",		0x0031C011,	PMB8876_VIC_BASE,		"ifx-vic",		"",			"AHB",		NULL,					0,									NULL,					0,									NULL,				0},
	{"DMAC",	0x0A141080,	PMB8876_DMAC_BASE,		"pl080-dmac",	"DMA",		"ML-AHB",	pmb8876_dmac_irqs,		ARRAY_SIZE(pmb8876_dmac_irqs),		NULL,					0,									NULL,				0},
	{"CAPCOM0",	0x00005011,	PMB8876_CAPCOM0_BASE,	"ifx-capcom",	"FPI2",		"FPI2",		pmb8876_capcom0_irqs,	ARRAY_SIZE(pmb8876_capcom0_irqs),	pmb8876_capcom0_gpios,	ARRAY_SIZE(pmb8876_capcom0_gpios),	NULL,				0},
	{"CAPCOM1",	0x00005011,	PMB8876_CAPCOM1_BASE,	"ifx-capcom",	"FPI2",		"FPI2",		pmb8876_capcom1_irqs,	ARRAY_SIZE(pmb8876_capcom1_irqs),	pmb8876_capcom1_gpios,	ARRAY_SIZE(pmb8876_capcom1_gpios),	NULL,				0},
	{"GPIO",	0xF023C032,	PMB8876_GPIO_BASE,		"ifx-gpio",		"FPI2",		"FPI2",		NULL,					0,									pmb8876_gpio_gpios,		ARRAY_SIZE(pmb8876_gpio_gpios),		NULL,				0},
	{"SCU",		0xF040C012,	PMB8876_SCU_BASE,		"ifx-scu-v2",	"WDT",		"FPI2",		pmb8876_scu_irqs,		ARRAY_SIZE(pmb8876_scu_irqs),		pmb8876_scu_gpios,		ARRAY_SIZE(pmb8876_scu_gpios),		NULL,				0},
	{"CGU",		0x00000001,	PMB8876_CGU_BASE,		"ifx-cgu",		"",			"FPI2",		pmb8876_cgu_irqs,		ARRAY_SIZE(pmb8876_cgu_irqs),		pmb8876_cgu_gpios,		ARRAY_SIZE(pmb8876_cgu_gpios),		NULL,				0},
	{"SCCU",	0x00000002,	PMB8876_SCCU_BASE,		"ifx-sccu",		"FPI2",		"FPI2",		pmb8876_sccu_irqs,		ARRAY_SIZE(pmb8876_sccu_irqs),		NULL,					0,									NULL,				0},
	{"RTC",		0xF049C011,	PMB8876_RTC_BASE,		"ifx-rtc",		"RTC",		"FPI2",		pmb8876_rtc_irqs,		ARRAY_SIZE(pmb8876_rtc_irqs),		NULL,					0,									NULL,				0},
	{"GPTU0",	0x0001C011,	PMB8876_GPTU0_BASE,		"ifx-gptu",		"FPI2",		"FPI2",		pmb8876_gptu0_irqs,		ARRAY_SIZE(pmb8876_gptu0_irqs),		NULL,					0,									NULL,				0},
	{"GPTU1",	0x0001C011,	PMB8876_GPTU1_BASE,		"ifx-gptu",		"FPI2",		"FPI2",		pmb8876_gptu1_irqs,		ARRAY_SIZE(pmb8876_gptu1_irqs),		NULL,					0,									NULL,				0},
	{"STM",		0x0000C011,	PMB8876_STM_BASE,		"ifx-stm",		"FPI2",		"FPI2",		NULL,					0,									NULL,					0,									NULL,				0},
	{"ADC",		0xF024C021,	PMB8876_ADC_BASE,		"ifx-adc",		"FPI2",		"FPI2",		pmb8876_adc_irqs,		ARRAY_SIZE(pmb8876_adc_irqs),		NULL,					0,									NULL,				0},
	{"KEYPAD",	0xF046C021,	PMB8876_KEYPAD_BASE,	"ifx-keypad",	"",			"FPI2",		pmb8876_keypad_irqs,	ARRAY_SIZE(pmb8876_keypad_irqs),	pmb8876_keypad_gpios,	ARRAY_SIZE(pmb8876_keypad_gpios),	NULL,				0},
	{"DSP",		0xF022C031,	PMB8876_DSP_BASE,		"ifx-dsp",		"DSP",		"FPI3",		NULL,					0,									pmb8876_dsp_gpios,		ARRAY_SIZE(pmb8876_dsp_gpios),		NULL,				0},
	{"GPRSCU",	0xF003C022,	PMB8876_GPRSCU_BASE,	"ifx-gprscu",	"FSYS",		"FPI3",		pmb8876_gprscu_irqs,	ARRAY_SIZE(pmb8876_gprscu_irqs),	NULL,					0,									NULL,				0},
	{"AFC",		0xF004C011,	PMB8876_AFC_BASE,		"ifx-afc",		"FSYS",		"FPI3",		NULL,					0,									NULL,					0,									NULL,				0},
	{"TPU",		0xF021C012,	PMB8876_TPU_BASE,		"ifx-tpu",		"FSYS",		"FPI3",		pmb8876_tpu_irqs,		ARRAY_SIZE(pmb8876_tpu_irqs),		pmb8876_tpu_gpios,		ARRAY_SIZE(pmb8876_tpu_gpios),		NULL,				0},
	{"CIF",		0xF052C012,	PMB8876_CIF_BASE,		"ifx-cif",		"AHB_PER",	"AHB_PER",	pmb8876_cif_irqs,		ARRAY_SIZE(pmb8876_cif_irqs),		pmb8876_cif_gpios,		ARRAY_SIZE(pmb8876_cif_gpios),		NULL,				0},
	{"DIF",		0xF043C012,	PMB8876_DIF_BASE,		"ifx-dif-v2",	"AHB_PER",	"AHB_PER",	pmb8876_dif_irqs,		ARRAY_SIZE(pmb8876_dif_irqs),		pmb8876_dif_gpios,		ARRAY_SIZE(pmb8876_dif_gpios),		pmb8876_dif_dma,	ARRAY_SIZE(pmb8876_dif_dma)},
	{"MMCI",	0xF041C022,	PMB8876_MMCI_BASE,		"ifx-mmci",		"MMCI",		"AHB_PER",	NULL,					0,									pmb8876_mmci_gpios,		ARRAY_SIZE(pmb8876_mmci_gpios),		NULL,				0},
	{"MCI",		0x00041180,	PMB8876_MCI_BASE,		"pl180-mci",	"",			"AHB_PER",	pmb8876_mci_irqs,		ARRAY_SIZE(pmb8876_mci_irqs),		NULL,					0,									pmb8876_mci_dma,	ARRAY_SIZE(pmb8876_mci_dma)},
	{"USIF",	0xF051C012,	PMB8876_USIF_BASE,		"ifx-usif",		"MMCI",		"AHB_PER",	pmb8876_usif_irqs,		ARRAY_SIZE(pmb8876_usif_irqs),		NULL,					0,									pmb8876_usif_dma,	ARRAY_SIZE(pmb8876_usif_dma)},
	{"I2C",		0xF057C012,	PMB8876_I2C_BASE,		"ifx-i2c-v2",	"AHB_PER",	"AHB_PER",	pmb8876_i2c_irqs,		ARRAY_SIZE(pmb8876_i2c_irqs),		pmb8876_i2c_gpios,		ARRAY_SIZE(pmb8876_i2c_gpios),		pmb8876_i2c_dma,	ARRAY_SIZE(pmb8876_i2c_dma)},
	{"MMICIF",	0xF053C012,	PMB8876_MMICIF_BASE,	"ifx-mmicif",	"FSYS",		"AHB_PER",	NULL,					0,									NULL,					0,									NULL,				0},
};

static const pmb887x_cpu_dedicated_pin_t pmb8876_dedicated_pins[] = {
	{"CC_CLK",		"SIM",	"CC_CLK"},
	{"CC_IO",		"SIM",	"CC_IO"},
	{"CC_RST",		"SIM",	"CC_RST"},
	{"EBU_CS0",		"EBU",	"CS0"},
	{"EBU_CS1",		"EBU",	"CS1"},
	{"EBU_CS2",		"EBU",	"CS2"},
	{"EBU_CS3",		"EBU",	"CS3"},
	{"RF_CLK",		"TPU",	"RFCLK"},
	{"RF_DATA",		"TPU",	"RFDATA"},
	{"USB_DMINUS",	"USB",	"DMINUS"},
	{"USB_DPLUS",	"USB",	"DPLUS"},
};

static const uint32_t pmb8876_gpio_reset[] = {
	0xA100, 0xA100, 0xA100, 0xA100, 0xA100, 0xA100, 0xA100, 0xA100,
	0xA100, 0xA100, 0xA100, 0xC100, 0xC100, 0xA100, 0xA100, 0xA100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100,
	0xC100, 0xA100, 0xA100, 0xC100, 0x8100, 0x8100, 0xC100, 0xC100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100,
	0xC100, 0xC100, 0xC801, 0xC100, 0xC100, 0xC100, 0xC100, 0xA100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xA100, 0xA100, 0xA100,
	0xC100, 0xC100, 0xC900, 0x8900, 0x0010, 0xC100, 0xC100, 0xA100,
	0x0811, 0x0811, 0x0811, 0x0811, 0x0811, 0x0811, 0x0811, 0x0811,
	0x0811, 0x0811, 0x0811, 0x0811, 0x0811, 0xA100, 0xC100, 0xC100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100,
	0xA100, 0xA100, 0xA100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xA100,
	0xC100, 0xC100,
};

static const pmb887x_cpu_t pmb8876_cpu = {
	.modules = pmb8876_modules,
	.modules_count = ARRAY_SIZE(pmb8876_modules),
	.dedicated_pins = pmb8876_dedicated_pins,
	.dedicated_pins_count = ARRAY_SIZE(pmb8876_dedicated_pins),
	.gpio_reset = pmb8876_gpio_reset,
	.gpio_reset_count = ARRAY_SIZE(pmb8876_gpio_reset),
	.dsp_config = &pmb8876_dsp_config,
};

static const IfxDspPeripheralConfig pmb8875_dsp_peripherals[] = {
	{
		.name = "INT",
		.type = IFX_DSP_PERIPHERAL_INTERRUPT,
		.base = 0xE600,
		.size = 0x0016,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_interrupt_debug_regs,
	},
	{
		.name = "CIPH",
		.type = IFX_DSP_PERIPHERAL_CIPHER,
		.base = 0xE620,
		.size = 0x0010,
		.ram_base = PMB8875_TEAK_CIPHER_RAM_BASE,
		.ram_size = PMB8875_TEAK_CIPHER_RAM_SIZE,
		.regs = &ifx_dsp_cipher_debug_regs,
	},
	{
		.name = "TMR1",
		.type = IFX_DSP_PERIPHERAL_TIMER1,
		.base = 0xE630,
		.size = 0x0004,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_timer1_debug_regs,
	},
	{
		.name = "TMR2",
		.type = IFX_DSP_PERIPHERAL_TIMER2,
		.base = 0xE634,
		.size = 0x0003,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_timer2_debug_regs,
	},
	{
		.name = "EQ",
		.type = IFX_DSP_PERIPHERAL_EQUALIZER,
		.base = 0xE640,
		.size = 0x0007,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_equalizer_debug_regs,
	},
	{
		.name = "CHDEC",
		.type = IFX_DSP_PERIPHERAL_CHANNEL_DECODER,
		.base = 0xE650,
		.size = 0x0010,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_channel_decoder_debug_regs,
	},
	{
		.name = "AFE",
		.type = IFX_DSP_PERIPHERAL_AFE,
		.version = 1,
		.base = 0xE670,
		.size = 0x0007,
		.ram_base = PMB8875_TEAK_AFE_RAM_BASE,
		.ram_size = PMB8875_TEAK_AFE_RAM_SIZE,
		.regs = &ifx_dsp_afev1_debug_regs,
	},
	{
		.name = "BB",
		.type = IFX_DSP_PERIPHERAL_BASEBAND,
		.base = 0xE680,
		.size = 0x000D,
		.ram_base = PMB8875_TEAK_DEMODULATOR_RAM_BASE,
		.ram_size = PMB8875_TEAK_DEMODULATOR_RAM_SIZE,
		.regs = &ifx_dsp_baseband_debug_regs,
	},
	{
		.name = "MCS",
		.type = IFX_DSP_PERIPHERAL_MCS,
		.base = 0xE690,
		.size = 0x0006,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_mcs_debug_regs,
	},
	{
		.name = "DSP",
		.type = IFX_DSP_PERIPHERAL_DSP,
		.base = 0xE6A0,
		.size = 0x0009,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_dsp_debug_regs,
	},
	{
		.name = "MOD",
		.type = IFX_DSP_PERIPHERAL_MODULATOR,
		.base = 0xE6B0,
		.size = 0x000B,
		.ram_base = PMB8875_TEAK_MODULATOR_RAM_BASE,
		.ram_size = PMB8875_TEAK_MODULATOR_RAM_SIZE,
		.regs = &ifx_dsp_modulator_debug_regs,
	},
	{
		.name = "SSC",
		.type = IFX_DSP_PERIPHERAL_SSC,
		.base = 0xE6C0,
		.size = 0x0009,
		.ram_base = 0,
		.ram_size = 0,
		.regs = &ifx_dsp_ssc_debug_regs,
	},
	{
		.name = "I2S1",
		.type = IFX_DSP_PERIPHERAL_I2S,
		.base = 0xE6D0,
		.size = 0x000B,
		.ram_base = PMB8875_TEAK_I2S1_RAM_BASE,
		.ram_size = PMB8875_TEAK_I2S1_RAM_SIZE,
		.regs = &ifx_dsp_i2s_debug_regs,
	},
	{
		.name = "I2S2",
		.type = IFX_DSP_PERIPHERAL_I2S,
		.base = 0xE6E0,
		.size = 0x000B,
		.ram_base = PMB8875_TEAK_I2S2_RAM_BASE,
		.ram_size = PMB8875_TEAK_I2S2_RAM_SIZE,
		.regs = &ifx_dsp_i2s_debug_regs,
	},
	{
		.name = "I2S3",
		.type = IFX_DSP_PERIPHERAL_I2S_TX,
		.base = 0xE6F0,
		.size = 0x000B,
		.ram_base = PMB8875_TEAK_I2S3_RAM_BASE,
		.ram_size = PMB8875_TEAK_I2S3_RAM_SIZE,
		.regs = &ifx_dsp_i2s_tx_debug_regs,
	},
};

static const IfxDspConfig pmb8875_dsp_config = {
	.name = "pmb8875",
	.default_rom_version = 0x0602,
	.hardware_version = 0xE001,
	.page_field_mask = 0x0001,
	.program_page_shift = 1,
	.program_rom_base = PMB8875_TEAK_PROM_FIXED_BASE,
	.program_bank_base = PMB8875_TEAK_PROM_PAGE0_BASE,
	.program_bank_count = 2,
	.data_rom_base = PMB8875_TEAK_DROM_FIXED_BASE,
	.data_bank_base = PMB8875_TEAK_DROM_PAGE0_BASE,
	.data_bank_count = 2,
	.shared_base = PMB8875_TEAK_SHARED_RAM_BASE,
	.shared_size = PMB8875_TEAK_SHARED_RAM_SIZE,
	.y_space_base = PMB8875_TEAK_YRAM_BASE,
	.mmio_base = PMB8875_TEAK_INT_BASE,
	.mmio_size = 0x0100,
	.peripherals = pmb8875_dsp_peripherals,
	.peripheral_count = ARRAY_SIZE(pmb8875_dsp_peripherals),
};

static const int pmb8875_usart0_irqs[] = {
	PMB8875_USART0_TX_IRQ,
	PMB8875_USART0_TBUF_IRQ,
	PMB8875_USART0_RX_IRQ,
	PMB8875_USART0_ERR_IRQ,
	PMB8875_USART0_ABSTART_IRQ,
	PMB8875_USART0_ABDET_IRQ,
	PMB8875_USART0_CTS_IRQ,
	PMB8875_USART0_TMO_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_usart0_gpios[] = {
	{"RXD",	PMB8875_GPIO_USART0_RXD,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"TXD",	PMB8875_GPIO_USART0_TXD,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"RTS",	PMB8875_GPIO_USART0_RTS,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CTS",	PMB8875_GPIO_USART0_CTS,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_dma_t pmb8875_usart0_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	0,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	1,	0},
};

static const int pmb8875_ssc_irqs[] = {
	PMB8875_SSC_TX_IRQ,
	PMB8875_SSC_RX_IRQ,
	PMB8875_SSC_ERR_IRQ,
	PMB8875_SSC_TMO_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_ssc_gpios[] = {
	{"SCLK",	PMB8875_GPIO_SSC2_SCLK,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MTSR",	PMB8875_GPIO_SSC2_MTSR,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MRST",	PMB8875_GPIO_SSC2_MRST,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_dma_t pmb8875_ssc_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	2,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	3,	0},
};

static const int pmb8875_sim_irqs[] = {
	PMB8875_SIM_ERR_IRQ,
	PMB8875_SIM_IN_IRQ,
	PMB8875_SIM_OK_IRQ
};

static const pmb887x_cpu_module_dma_t pmb8875_sim_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	8,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	8,	0},
};

static const int pmb8875_usart1_irqs[] = {
	PMB8875_USART1_TX_IRQ,
	PMB8875_USART1_TBUF_IRQ,
	PMB8875_USART1_RX_IRQ,
	PMB8875_USART1_ERR_IRQ,
	PMB8875_USART1_ABSTART_IRQ,
	PMB8875_USART1_ABDET_IRQ,
	PMB8875_USART1_CTS_IRQ,
	PMB8875_USART1_TMO_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_usart1_gpios[] = {
	{"RXD",	PMB8875_GPIO_USART1_RXD,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"TXD",	PMB8875_GPIO_USART1_TXD,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"RTS",	PMB8875_GPIO_USART1_RTS,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CTS",	PMB8875_GPIO_USART1_CTS,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_dma_t pmb8875_usart1_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	6,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	7,	0},
};

static const int pmb8875_dif_irqs[] = {
	PMB8875_DIF_TX_IRQ,
	PMB8875_DIF_RX_IRQ,
	PMB8875_DIF_ERR_IRQ,
	PMB8875_DIF_TMO_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_dif_gpios[] = {
	{"SCLK",	PMB8875_GPIO_DIF_CLK,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MTSR",	PMB8875_GPIO_DIF_DAT,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"RS",		PMB8875_GPIO_DIF_RS,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CS",		PMB8875_GPIO_DIF_CS,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"RESET",	PMB8875_GPIO_DIF_RESET,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"MRST",	PMB8875_GPIO_DSPIN1,	3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_dma_t pmb8875_dif_dma[] = {
	{"TX",	PMB887X_DMAC_BUS_AHB1,	4,	0},
	{"RX",	PMB887X_DMAC_BUS_AHB1,	5,	0},
};

static const int pmb8875_usb_irqs[] = {
	PMB8875_USB_IRQ
};

static const pmb887x_cpu_module_dma_t pmb8875_usb_dma[] = {
	{"EP1",	PMB887X_DMAC_BUS_AHB1,	9,	0},
	{"EP2",	PMB887X_DMAC_BUS_AHB1,	10,	0},
	{"EP3",	PMB887X_DMAC_BUS_AHB1,	11,	0},
	{"EP4",	PMB887X_DMAC_BUS_AHB1,	12,	0},
};

static const int pmb8875_dmac_irqs[] = {
	PMB8875_DMAC_ERR_IRQ,
	PMB8875_DMAC_CH0_IRQ,
	PMB8875_DMAC_CH1_IRQ,
	PMB8875_DMAC_CH2_IRQ,
	PMB8875_DMAC_CH3_IRQ,
	PMB8875_DMAC_CH4_IRQ,
	PMB8875_DMAC_CH5_IRQ,
	PMB8875_DMAC_CH6_IRQ,
	PMB8875_DMAC_CH7_IRQ
};

static const int pmb8875_capcom0_irqs[] = {
	PMB8875_CAPCOM0_T0_IRQ,
	PMB8875_CAPCOM0_T1_IRQ,
	PMB8875_CAPCOM0_CC0_IRQ,
	PMB8875_CAPCOM0_CC1_IRQ,
	PMB8875_CAPCOM0_CC2_IRQ,
	PMB8875_CAPCOM0_CC3_IRQ,
	PMB8875_CAPCOM0_CC4_IRQ,
	PMB8875_CAPCOM0_CC5_IRQ,
	PMB8875_CAPCOM0_CC6_IRQ,
	PMB8875_CAPCOM0_CC7_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_capcom0_gpios[] = {
	{"CC0",	PMB8875_GPIO_KP_IN3,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC6",	PMB8875_GPIO_USART0_RTS,	2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const int pmb8875_capcom1_irqs[] = {
	PMB8875_CAPCOM1_T0_IRQ,
	PMB8875_CAPCOM1_T1_IRQ,
	PMB8875_CAPCOM1_CC0_IRQ,
	PMB8875_CAPCOM1_CC1_IRQ,
	PMB8875_CAPCOM1_CC2_IRQ,
	PMB8875_CAPCOM1_CC3_IRQ,
	PMB8875_CAPCOM1_CC4_IRQ,
	PMB8875_CAPCOM1_CC5_IRQ,
	PMB8875_CAPCOM1_CC6_IRQ,
	PMB8875_CAPCOM1_CC7_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_capcom1_gpios[] = {
	{"CC0",	PMB8875_GPIO_KP_IN5,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC2",	PMB8875_GPIO_USART0_CTS,	2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC6",	PMB8875_GPIO_DSPOUT0,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC3",	PMB8875_GPIO_USART1_CTS,	2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC7",	PMB8875_GPIO_SSC2_MRST,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"CC5",	PMB8875_GPIO_CC_VZ,			2,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_gpio_t pmb8875_gpio_gpios[] = {
	{"MON4",	PMB8875_GPIO_KP_OUT0,	1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const int pmb8875_scu_irqs[] = {
	PMB8875_SCU_EXTI0_IRQ,
	PMB8875_SCU_EXTI1_IRQ,
	PMB8875_SCU_EXTI2_IRQ,
	PMB8875_SCU_EXTI3_IRQ,
	PMB8875_SCU_EXTI4_IRQ,
	PMB8875_SCU_PM_INT_IRQ,
	PMB8875_SCU_DSP0_IRQ,
	PMB8875_SCU_DSP1_IRQ,
	PMB8875_SCU_DSP2_IRQ,
	PMB8875_SCU_DSP3_IRQ,
	PMB8875_SCU_UNK0_IRQ,
	PMB8875_SCU_UNK1_IRQ,
	PMB8875_SCU_UNK2_IRQ,
	PMB8875_SCU_UNK3_IRQ,
	PMB8875_SCU_UNK4_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_scu_gpios[] = {
	{"EXTI0",	PMB8875_GPIO_KP_IN0,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI0",	PMB8875_GPIO_KP_IN0,		6,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI1",	PMB8875_GPIO_KP_OUT0,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI1",	PMB8875_GPIO_KP_OUT0,		6,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI2",	PMB8875_GPIO_USART0_RXD,	3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI3",	PMB8875_GPIO_USART1_RXD,	3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI2",	PMB8875_GPIO_I2C_SDA,		2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI2",	PMB8875_GPIO_I2C_SDA,		6,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI4",	PMB8875_GPIO_RF_STR0,		1,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI4",	PMB8875_GPIO_RF_STR0,		5,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
	{"EXTI4",	PMB8875_GPIO_CLKOUT0,		3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_NONE},
};

static const int pmb8875_cgu_irqs[] = {
	PMB8875_CGU_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_cgu_gpios[] = {
	{"CLK32",	PMB8875_GPIO_SSC2_MTSR,	3,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"CLK32",	PMB8875_GPIO_DSPIN0,	1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const int pmb8875_sccu_irqs[] = {
	PMB8875_SCCU_WAKE_IRQ,
	PMB8875_SCCU_HWWUP_IRQ
};

static const int pmb8875_rtc_irqs[] = {
	PMB8875_RTC_IRQ
};

static const int pmb8875_i2c_irqs[] = {
	PMB8875_I2C_DATA_IRQ,
	PMB8875_I2C_PROTO_IRQ,
	PMB8875_I2C_END_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_i2c_gpios[] = {
	{"SCL",	PMB8875_GPIO_I2C_SCL,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"SDA",	PMB8875_GPIO_I2C_SDA,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const int pmb8875_gptu0_irqs[] = {
	PMB8875_GPTU0_SRC7_IRQ,
	PMB8875_GPTU0_SRC6_IRQ,
	PMB8875_GPTU0_SRC5_IRQ,
	PMB8875_GPTU0_SRC4_IRQ,
	PMB8875_GPTU0_SRC3_IRQ,
	PMB8875_GPTU0_SRC2_IRQ,
	PMB8875_GPTU0_SRC1_IRQ,
	PMB8875_GPTU0_SRC0_IRQ
};

static const int pmb8875_gptu1_irqs[] = {
	PMB8875_GPTU1_SRC7_IRQ,
	PMB8875_GPTU1_SRC6_IRQ,
	PMB8875_GPTU1_SRC5_IRQ,
	PMB8875_GPTU1_SRC4_IRQ,
	PMB8875_GPTU1_SRC3_IRQ,
	PMB8875_GPTU1_SRC2_IRQ,
	PMB8875_GPTU1_SRC1_IRQ,
	PMB8875_GPTU1_SRC0_IRQ
};

static const int pmb8875_adc_irqs[] = {
	PMB8875_ADC_INT0_IRQ,
	PMB8875_ADC_INT1_IRQ
};

static const int pmb8875_keypad_irqs[] = {
	PMB8875_KEYPAD_INT0_IRQ,
	PMB8875_KEYPAD_INT1_IRQ,
	PMB8875_KEYPAD_INT2_IRQ,
	PMB8875_KEYPAD_INT3_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_keypad_gpios[] = {
	{"IN0",		PMB8875_GPIO_KP_IN0,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN1",		PMB8875_GPIO_KP_IN1,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN2",		PMB8875_GPIO_KP_IN2,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN3",		PMB8875_GPIO_KP_IN3,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN4",		PMB8875_GPIO_KP_IN4,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"OUT7",	PMB8875_GPIO_KP_IN4,	1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"IN5",		PMB8875_GPIO_KP_IN5,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"OUT6",	PMB8875_GPIO_KP_IN5,	1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"IN6",		PMB8875_GPIO_KP_IN6,	0,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"OUT5",	PMB8875_GPIO_KP_IN6,	1,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"OUT0",	PMB8875_GPIO_KP_OUT0,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"OUT1",	PMB8875_GPIO_KP_OUT1,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"OUT2",	PMB8875_GPIO_KP_OUT2,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"OUT3",	PMB8875_GPIO_KP_OUT3,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"IN4",		PMB8875_GPIO_SSC2_SCLK,	3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN5",		PMB8875_GPIO_SSC2_MRST,	3,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
	{"IN6",		PMB8875_GPIO_I2S2_CLK0,	2,	PMB887X_GPIO_DIR_IN,	IFX_GPIO_PULL_UP},
};

static const pmb887x_cpu_module_gpio_t pmb8875_dsp_gpios[] = {
	{"DSPOUT0",		PMB8875_GPIO_DSPOUT0,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S2_CLK0",	PMB8875_GPIO_I2S2_CLK0,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S2_RX",		PMB8875_GPIO_I2S2_RX,	0,	PMB887X_GPIO_DIR_IN,						IFX_GPIO_PULL_NONE},
	{"I2S2_TX",		PMB8875_GPIO_I2S2_TX,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S2_WA0",	PMB8875_GPIO_I2S2_WA0,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S1_CLK0",	PMB8875_GPIO_I2S1_CLK0,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S1_RX",		PMB8875_GPIO_I2S1_RX,	0,	PMB887X_GPIO_DIR_IN,						IFX_GPIO_PULL_NONE},
	{"I2S1_TX",		PMB8875_GPIO_I2S1_TX,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"I2S1_WA0",	PMB8875_GPIO_I2S1_WA0,	0,	PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
	{"DSPIN0",		PMB8875_GPIO_DSPIN0,	0,	PMB887X_GPIO_DIR_IN,						IFX_GPIO_PULL_NONE},
	{"DSPOUT1",		PMB8875_GPIO_DSPOUT1,	0,	PMB887X_GPIO_DIR_OUT,						IFX_GPIO_PULL_NONE},
	{"DSPIN1",		PMB8875_GPIO_DSPIN1,	0,	PMB887X_GPIO_DIR_IN,						IFX_GPIO_PULL_NONE},
};

static const int pmb8875_gprscu_irqs[] = {
	PMB8875_GPRSCU_INT0_IRQ,
	PMB8875_GPRSCU_INT1_IRQ
};

static const int pmb8875_tpu_irqs[] = {
	PMB8875_TPU_INT_GP0_IRQ,
	PMB8875_TPU_INT_GP1_IRQ,
	PMB8875_TPU_INT_GP2_IRQ,
	PMB8875_TPU_INT_GP3_IRQ,
	PMB8875_TPU_INT_GP4_IRQ,
	PMB8875_TPU_INT_GP5_IRQ,
	PMB8875_TPU_INT0_IRQ,
	PMB8875_TPU_INT1_IRQ
};

static const pmb887x_cpu_module_gpio_t pmb8875_tpu_gpios[] = {
	{"RFSTR0",	PMB8875_GPIO_RF_STR0,	0,	PMB887X_GPIO_DIR_OUT,	IFX_GPIO_PULL_NONE},
};

static const pmb887x_cpu_module_t pmb8875_modules[] = {
	{"EBU",		0x0014C004,	PMB8875_EBU_BASE,		"ifx-ebu",		"FSYS",		"",	NULL,					0,									NULL,					0,									NULL,				0},
	{"USART0",	0x000044E2,	PMB8875_USART0_BASE,	"ifx-usart",	"FPI1",		"",	pmb8875_usart0_irqs,	ARRAY_SIZE(pmb8875_usart0_irqs),	pmb8875_usart0_gpios,	ARRAY_SIZE(pmb8875_usart0_gpios),	pmb8875_usart0_dma,	ARRAY_SIZE(pmb8875_usart0_dma)},
	{"SSC",		0x00004525,	PMB8875_SSC_BASE,		"ifx-ssc",		"FPI1",		"",	pmb8875_ssc_irqs,		ARRAY_SIZE(pmb8875_ssc_irqs),		pmb8875_ssc_gpios,		ARRAY_SIZE(pmb8875_ssc_gpios),		pmb8875_ssc_dma,	ARRAY_SIZE(pmb8875_ssc_dma)},
	{"SIM",		0xF000C032,	PMB8875_SIM_BASE,		"ifx-sim",		"FPI1",		"",	pmb8875_sim_irqs,		ARRAY_SIZE(pmb8875_sim_irqs),		NULL,					0,									pmb8875_sim_dma,	ARRAY_SIZE(pmb8875_sim_dma)},
	{"USART1",	0x000044E2,	PMB8875_USART1_BASE,	"ifx-usart",	"FPI1",		"",	pmb8875_usart1_irqs,	ARRAY_SIZE(pmb8875_usart1_irqs),	pmb8875_usart1_gpios,	ARRAY_SIZE(pmb8875_usart1_gpios),	pmb8875_usart1_dma,	ARRAY_SIZE(pmb8875_usart1_dma)},
	{"DIF",		0xF043C000,	PMB8875_DIF_BASE,		"ifx-dif-v1",	"FPI1",		"",	pmb8875_dif_irqs,		ARRAY_SIZE(pmb8875_dif_irqs),		pmb8875_dif_gpios,		ARRAY_SIZE(pmb8875_dif_gpios),		pmb8875_dif_dma,	ARRAY_SIZE(pmb8875_dif_dma)},
	{"USB",		0xF047C000,	PMB8875_USB_BASE,		"ifx-usb",		"CLK48M",	"",	pmb8875_usb_irqs,		ARRAY_SIZE(pmb8875_usb_irqs),		NULL,					0,									pmb8875_usb_dma,	ARRAY_SIZE(pmb8875_usb_dma)},
	{"VIC",		0x0031C001,	PMB8875_VIC_BASE,		"ifx-vic",		"",			"",	NULL,					0,									NULL,					0,									NULL,				0},
	{"DMAC",	0x02041080,	PMB8875_DMAC_BASE,		"pl080-dmac",	"DMA",		"",	pmb8875_dmac_irqs,		ARRAY_SIZE(pmb8875_dmac_irqs),		NULL,					0,									NULL,				0},
	{"CAPCOM0",	0x00005003,	PMB8875_CAPCOM0_BASE,	"ifx-capcom",	"FPI2",		"",	pmb8875_capcom0_irqs,	ARRAY_SIZE(pmb8875_capcom0_irqs),	pmb8875_capcom0_gpios,	ARRAY_SIZE(pmb8875_capcom0_gpios),	NULL,				0},
	{"CAPCOM1",	0x00005003,	PMB8875_CAPCOM1_BASE,	"ifx-capcom",	"FPI2",		"",	pmb8875_capcom1_irqs,	ARRAY_SIZE(pmb8875_capcom1_irqs),	pmb8875_capcom1_gpios,	ARRAY_SIZE(pmb8875_capcom1_gpios),	NULL,				0},
	{"GPIO",	0xF023C000,	PMB8875_GPIO_BASE,		"ifx-gpio",		"FPI2",		"",	NULL,					0,									pmb8875_gpio_gpios,		ARRAY_SIZE(pmb8875_gpio_gpios),		NULL,				0},
	{"SCU",		0xF040C000,	PMB8875_SCU_BASE,		"ifx-scu-v1",	"WDT",		"",	pmb8875_scu_irqs,		ARRAY_SIZE(pmb8875_scu_irqs),		pmb8875_scu_gpios,		ARRAY_SIZE(pmb8875_scu_gpios),		NULL,				0},
	{"CGU",		0x00000001,	PMB8875_CGU_BASE,		"ifx-cgu",		"",			"",	pmb8875_cgu_irqs,		ARRAY_SIZE(pmb8875_cgu_irqs),		pmb8875_cgu_gpios,		ARRAY_SIZE(pmb8875_cgu_gpios),		NULL,				0},
	{"SCCU",	0x00000002,	PMB8875_SCCU_BASE,		"ifx-sccu",		"FPI2",		"",	pmb8875_sccu_irqs,		ARRAY_SIZE(pmb8875_sccu_irqs),		NULL,					0,									NULL,				0},
	{"RTC",		0xF049C000,	PMB8875_RTC_BASE,		"ifx-rtc",		"RTC",		"",	pmb8875_rtc_irqs,		ARRAY_SIZE(pmb8875_rtc_irqs),		NULL,					0,									NULL,				0},
	{"I2C",		0x00004604,	PMB8875_I2C_BASE,		"ifx-i2c-v1",	"FPI2",		"",	pmb8875_i2c_irqs,		ARRAY_SIZE(pmb8875_i2c_irqs),		pmb8875_i2c_gpios,		ARRAY_SIZE(pmb8875_i2c_gpios),		NULL,				0},
	{"GPTU0",	0x0001C002,	PMB8875_GPTU0_BASE,		"ifx-gptu",		"FPI2",		"",	pmb8875_gptu0_irqs,		ARRAY_SIZE(pmb8875_gptu0_irqs),		NULL,					0,									NULL,				0},
	{"GPTU1",	0x0001C002,	PMB8875_GPTU1_BASE,		"ifx-gptu",		"FPI2",		"",	pmb8875_gptu1_irqs,		ARRAY_SIZE(pmb8875_gptu1_irqs),		NULL,					0,									NULL,				0},
	{"STM",		0x0000C002,	PMB8875_STM_BASE,		"ifx-stm",		"FPI2",		"",	NULL,					0,									NULL,					0,									NULL,				0},
	{"ADC",		0xF024C010,	PMB8875_ADC_BASE,		"ifx-adc",		"FPI2",		"",	pmb8875_adc_irqs,		ARRAY_SIZE(pmb8875_adc_irqs),		NULL,					0,									NULL,				0},
	{"KEYPAD",	0xF046C000,	PMB8875_KEYPAD_BASE,	"ifx-keypad",	"",			"",	pmb8875_keypad_irqs,	ARRAY_SIZE(pmb8875_keypad_irqs),	pmb8875_keypad_gpios,	ARRAY_SIZE(pmb8875_keypad_gpios),	NULL,				0},
	{"DSP",		0xF022C010,	PMB8875_DSP_BASE,		"ifx-dsp",		"DSP",		"",	NULL,					0,									pmb8875_dsp_gpios,		ARRAY_SIZE(pmb8875_dsp_gpios),		NULL,				0},
	{"GPRSCU",	0xF003C010,	PMB8875_GPRSCU_BASE,	"ifx-gprscu",	"FSYS",		"",	pmb8875_gprscu_irqs,	ARRAY_SIZE(pmb8875_gprscu_irqs),	NULL,					0,									NULL,				0},
	{"AFC",		0xF004C000,	PMB8875_AFC_BASE,		"ifx-afc",		"FSYS",		"",	NULL,					0,									NULL,					0,									NULL,				0},
	{"TPU",		0xF021C000,	PMB8875_TPU_BASE,		"ifx-tpu",		"FSYS",		"",	pmb8875_tpu_irqs,		ARRAY_SIZE(pmb8875_tpu_irqs),		pmb8875_tpu_gpios,		ARRAY_SIZE(pmb8875_tpu_gpios),		NULL,				0},
};

static const pmb887x_cpu_dedicated_pin_t pmb8875_dedicated_pins[] = {
	{"CC_CLK",		"SIM",	"CC_CLK"},
	{"CC_IO",		"SIM",	"CC_IO"},
	{"CC_RST",		"SIM",	"CC_RST"},
	{"EBU_CS0",		"EBU",	"CS0"},
	{"EBU_CS1",		"EBU",	"CS1"},
	{"EBU_CS2",		"EBU",	"CS2"},
	{"EBU_CS3",		"EBU",	"CS3"},
	{"RF_CLK",		"TPU",	"RFCLK"},
	{"RF_DATA",		"TPU",	"RFDATA"},
	{"USB_DMINUS",	"USB",	"DMINUS"},
	{"USB_DPLUS",	"USB",	"DPLUS"},
};

static const uint32_t pmb8875_gpio_reset[] = {
	0xA100, 0xA100, 0xA100, 0xA100, 0xA100, 0xA100, 0xA100, 0xA100,
	0xA100, 0xA100, 0xA100, 0xC100, 0xC100, 0xA100, 0xA100, 0xA100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100,
	0xC100, 0xC100, 0xA100, 0xC100, 0x8100, 0x8100, 0x0810, 0xC100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xC100,
	0xC100, 0xC100, 0xC801, 0xC100, 0xC100, 0xC100, 0xC100, 0xA100,
	0xC100, 0xC100, 0xC100, 0xC100, 0xC100, 0xA100, 0xA100, 0xA100,
	0xC100, 0xC100, 0xC900, 0x8900, 0x0010, 0xC100, 0xC100, 0xA100,
	0x0811, 0x0811, 0x0811, 0x0811, 0x0811, 0x0811, 0x0811, 0x0811,
	0x0811, 0x0811, 0x0811, 0x0811, 0x0811,
};

static const pmb887x_cpu_t pmb8875_cpu = {
	.modules = pmb8875_modules,
	.modules_count = ARRAY_SIZE(pmb8875_modules),
	.dedicated_pins = pmb8875_dedicated_pins,
	.dedicated_pins_count = ARRAY_SIZE(pmb8875_dedicated_pins),
	.gpio_reset = pmb8875_gpio_reset,
	.gpio_reset_count = ARRAY_SIZE(pmb8875_gpio_reset),
	.dsp_config = &pmb8875_dsp_config,
};

const pmb887x_cpu_t *pmb887x_cpu_get(int cpu_id) {
	switch (cpu_id) {
		case CPU_PMB8878:
			return &pmb8878_cpu;

		case CPU_PMB8876:
			return &pmb8876_cpu;

		case CPU_PMB8875:
			return &pmb8875_cpu;

		default:
			hw_error("Invalid CPU type: %d", cpu_id);
	}
	return NULL;
}
