#include "hw/arm/pmb887x/board/memory.h"

#include "hw/arm/pmb887x/board/board.h"
#include "hw/arm/pmb887x/utils/toml.h"
#include "hw/core/sysbus.h"
#include "hw/core/qdev.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"
#include "hw/block/cfi-flash.h"

#define PMB887X_NOR_FLASH_PID_WORDS 3

static void memory_get_nor_flash_pid(toml_datum_t table, uint32_t pid[PMB887X_NOR_FLASH_PID_WORDS]) {
	toml_datum_t value = toml_seek(table, "flash.pid");
	if (value.type != TOML_ARRAY) {
		pid[0] = toml_table_get_uint32(table, "flash.pid", 0, true);
		return;
	}
	if (value.u.arr.size == 0 || value.u.arr.size > PMB887X_NOR_FLASH_PID_WORDS)
		toml_fail(value, "'flash.pid' must have 1 to %d device ID words", PMB887X_NOR_FLASH_PID_WORDS);
	for (int i = 0; i < value.u.arr.size; i++)
		pid[i] = toml_array_get_uint32(value, i, 0, true);
}

DeviceState *pmb887x_board_create_nor_flash(const char *id, toml_datum_t table) {
	pmb887x_board_t *board = pmb887x_board();
	uint32_t vid = toml_table_get_uint32(table, "flash.vid", 0, true);
	uint32_t pid[PMB887X_NOR_FLASH_PID_WORDS] = { 0 };
	memory_get_nor_flash_pid(table, pid);
	bool dyb_protected = toml_table_get_bool(table, "flash.dyb_protected", false, false);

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
	qdev_prop_set_uint32(flash, "offset", board->flash_offset);
	qdev_prop_set_bit(flash, "dyb-protected", dyb_protected);
	if (flash_blk)
		object_property_set_link(OBJECT(flash), "storage", OBJECT(flash_blk), &error_fatal);
	sysbus_realize_and_unref(SYS_BUS_DEVICE(flash), &error_fatal);

	MemoryRegion *region = sysbus_mmio_get_region(SYS_BUS_DEVICE(flash), 0);
	memory_region_set_fetch_kind(region, PMB887X_FETCH_FLASH);
	board->flash_offset += memory_region_size(region);
	return flash;
}
