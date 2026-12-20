#pragma once

#include "qemu/osdep.h"

#include "hw/arm/pmb887x/dsp/config.h"

enum {
	PMB887X_DMAC_BUS_AHB1 = 0,
	PMB887X_DMAC_BUS_AHB2,
};

#define PMB887X_GPIO_DIR_IN		(1 << 0)
#define PMB887X_GPIO_DIR_OUT	(1 << 1)

typedef struct pmb887x_cpu_t pmb887x_cpu_t;
typedef struct pmb887x_cpu_module_t pmb887x_cpu_module_t;
typedef struct pmb887x_cpu_module_gpio_t pmb887x_cpu_module_gpio_t;
typedef struct pmb887x_cpu_module_dma_t pmb887x_cpu_module_dma_t;
typedef struct pmb887x_cpu_dedicated_pin_t pmb887x_cpu_dedicated_pin_t;

struct pmb887x_cpu_t {
	const pmb887x_cpu_module_t *modules;
	size_t modules_count;
	const pmb887x_cpu_dedicated_pin_t *dedicated_pins;
	size_t dedicated_pins_count;
	const uint32_t *gpio_reset;
	size_t gpio_reset_count;
	const pmb887x_dsp_config_t *dsp_config;
};

struct pmb887x_cpu_dedicated_pin_t {
	const char *name;
	const char *module;
	const char *line;
};

struct pmb887x_cpu_module_t {
	const char name[64];
	uint32_t id;
	uint32_t base;
	const char dev[64];
	const char clock[64];
	const char bus[64];

	const int *irqs;
	size_t irqs_count;

	const pmb887x_cpu_module_gpio_t *gpios;
	size_t gpios_count;

	const pmb887x_cpu_module_dma_t *dma;
	size_t dma_count;
};

enum pmb887x_gpio_pull {
	PMB887X_GPIO_PULL_NONE,
	PMB887X_GPIO_PULL_UP,
	PMB887X_GPIO_PULL_DOWN,
};

struct pmb887x_cpu_module_gpio_t {
	const char name[64];
	int pin;
	int alt;
	uint32_t directions;
	enum pmb887x_gpio_pull pull;
};

struct pmb887x_cpu_module_dma_t {
	const char channel[64];
	int bus;
	int request;
	int sel;
};

const pmb887x_cpu_t *pmb887x_cpu_get(int cpu_id);
