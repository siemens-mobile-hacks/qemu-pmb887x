#include "hw/arm/pmb887x/board/memory.h"

#include "hw/core/sysbus.h"
#include "hw/core/qdev.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"
#include "hw/block/cfi-flash.h"

DeviceState *pmb887x_board_create_nor_flash(
	const char *id,
	uint32_t vid,
	const uint32_t pid[PMB887X_NOR_FLASH_PID_WORDS],
	uint32_t offset,
	bool dyb_protected
) {
	DeviceState *flash_blk = qdev_find_recursive(sysbus_get_default(), "FULLFLASH");

	g_autofree char *otp0_env = g_strdup_printf("PMB887X_%s_OTP0", id);
	g_autofree char *otp1_env = g_strdup_printf("PMB887X_%s_OTP1", id);
	g_autofree char *otp0_file_env = g_strdup_printf("PMB887X_%s_OTP0_FILE", id);
	g_autofree char *otp1_file_env = g_strdup_printf("PMB887X_%s_OTP1_FILE", id);
	g_autofree char *efa_file_env = g_strdup_printf("PMB887X_%s_EFA_FILE", id);
	DeviceState *flash = qdev_new(TYPE_CFI_FLASH);
	flash->id = g_strdup(id);
	qdev_prop_set_string(flash, "name", id);
	qdev_prop_set_string(flash, "otp0-data", g_getenv(otp0_env) ?: ""); // ESN
	qdev_prop_set_string(flash, "otp1-data", g_getenv(otp1_env) ?: ""); // IMEI
	qdev_prop_set_string(flash, "otp0-file", g_getenv(otp0_file_env) ?: "");
	qdev_prop_set_string(flash, "otp1-file", g_getenv(otp1_file_env) ?: "");
	qdev_prop_set_string(flash, "efa-file", g_getenv(efa_file_env) ?: "");
	qdev_prop_set_uint16(flash, "vid", vid);
	qdev_prop_set_uint16(flash, "pid", pid[0]);
	qdev_prop_set_uint16(flash, "pid2", pid[1]);
	qdev_prop_set_uint16(flash, "pid3", pid[2]);
	qdev_prop_set_uint32(flash, "offset", offset);
	qdev_prop_set_bit(flash, "dyb-protected", dyb_protected);
	if (flash_blk)
		object_property_set_link(OBJECT(flash), "storage", OBJECT(flash_blk), &error_fatal);
	sysbus_realize_and_unref(SYS_BUS_DEVICE(flash), &error_fatal);

	MemoryRegion *region = sysbus_mmio_get_region(SYS_BUS_DEVICE(flash), 0);
	memory_region_set_fetch_kind(region, PMB887X_FETCH_FLASH);
	return flash;
}
