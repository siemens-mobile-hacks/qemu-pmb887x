/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "block/block.h"
#include "hw/core/bus-port.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/power/power-pin.h"
#include "hw/sd/sd.h"
#include "hw/sd/sd-slot.h"
#include "qapi/error.h"
#include "qobject/qdict.h"
#include "qemu/option.h"
#include "qemu/units.h"
#include "system/block-backend.h"
#include "system/blockdev.h"
#include "system/reset.h"

#define TYPE_SD_SLOT "sd-slot"
OBJECT_DECLARE_SIMPLE_TYPE(SDSlot, SD_SLOT)

#define SDSC_CAPACITY_MAX (2 * GiB)
#define SDHC_CAPACITY_MAX (32 * GiB)
#define MMC3_CAPACITY_MAX (2 * GiB)

struct SDSlot {
    DeviceState parent_obj;
    QDevBusPort card_port;
    BusState *card_bus;
    SDBus unpowered_bus;
    qemu_irq cd;
    qemu_irq pins[SD_SIGNALS];
    uint32_t index;
    char *card_type;
    char *state_file;
    bool is_cd_pull_up;
    bool is_cd_active_high;
    PowerInput power;
    bool is_inserted;
};

/* SD Physical Layer Simplified Specification 2.00, section 6.6.1; MMC cards 3.x take the same range. */
static const PowerInputSpec sd_slot_power = {
    .name = "POWER",
    .min_mv = 2700,
    .max_mv = 3600,
};

static uint8_t sd_slot_get_wired_dat_lines(SDSlot *s) {
    uint8_t lines = 0;

    for (int signal = SD_SIGNAL_DAT0; signal < SD_SIGNALS; signal++)
        lines |= s->pins[signal] ? BIT(signal - SD_SIGNAL_DAT0) : 0;
    return lines;
}

static const char *sd_slot_get_card_type(SDSlot *s, BlockBackend *blk) {
    int64_t size = blk ? blk_getlength(blk) : 0;

    if (!s->card_type || !strcmp(s->card_type, "sd")) {
        if (size > SDHC_CAPACITY_MAX)
            return "sdxc";
        return size > SDSC_CAPACITY_MAX ? "sdhc" : "sdsc";
    }
    if (!strcmp(s->card_type, "mmc"))
        return size > MMC3_CAPACITY_MAX ? "mmc4" : "mmc3";
    return s->card_type;
}

static const char *sd_slot_find_card_profile(const char *card_type) {
    static const char *const PROFILES[][2] = {
        { "sdsc", "sd-2gb" },
        { "sdhc", "sdhc-4gb" },
        { "sdxc", "sdxc-128gb" },
        { "mmc3", "mmc-512mb" },
        { "mmc4", "mmc4-256mb" },
    };

    for (size_t i = 0; i < ARRAY_SIZE(PROFILES); i++) {
        if (!strcmp(card_type, PROFILES[i][0]))
            return PROFILES[i][1];
    }
    return NULL;
}

static DeviceState *sd_slot_create_card(QDevBusPort *port, Error **errp) {
    SDSlot *s = SD_SLOT(port->dev);
    DriveInfo *drive = drive_get(IF_SD, 0, s->index);
    BlockBackend *blk = drive ? blk_by_legacy_dinfo(drive) : NULL;
    const char *profile = sd_slot_find_card_profile(sd_slot_get_card_type(s, blk));

    if (!profile) {
        error_setg(errp, "unknown card type '%s', expected sd, sdsc, sdhc, sdxc, mmc, mmc3 or mmc4", s->card_type);
        return NULL;
    }

    DeviceState *card = qdev_new("sdmmc-card");
    qdev_prop_set_string(card, "profile", profile);
    if (s->state_file)
        qdev_prop_set_string(card, "state-file", s->state_file);
    qdev_prop_set_uint8(card, "wired-dat-lines", sd_slot_get_wired_dat_lines(s));
    if (blk)
        qdev_prop_set_drive_err(card, "drive", blk, errp);
    return card;
}

static bool sd_slot_reopen_snapshot(SDSlot *s, Error **errp) {
    DriveInfo *drive = drive_get(IF_SD, 0, s->index);
    BlockBackend *blk = drive ? blk_by_legacy_dinfo(drive) : NULL;
    BlockDriverState *old_bs = blk ? blk_bs(blk) : NULL;

    if (!old_bs || !(bdrv_get_flags(old_bs) & BDRV_O_TEMPORARY))
        return true;

    QDict *options = qdict_new();
    const char *format = qemu_opt_get(drive->opts, "format");
    if (format)
        qdict_put_str(options, "driver", format);

    const char *file = qemu_opt_get(drive->opts, "file");
    BlockDriverState *bs = bdrv_open(file, NULL, options, BDRV_O_RDWR | BDRV_O_SNAPSHOT, errp);
    if (!bs)
        return false;

    blk_remove_bs(blk);
    int ret = blk_insert_bs(blk, bs, errp);
    bdrv_unref(bs);
    return ret == 0;
}

/* A CD line pulled up to the slot supply stays low while the slot is unpowered, whatever the card does. */
static void sd_slot_update_cd(SDSlot *s) {
    DriveInfo *drive = drive_get(IF_SD, 0, s->index);
    bool has_card = s->is_inserted && drive && blk_is_inserted(blk_by_legacy_dinfo(drive));

    if (s->is_cd_pull_up && !power_input_is_on(&s->power)) {
        qemu_set_irq(s->cd, 0);
        return;
    }
    qemu_set_irq(s->cd, has_card == s->is_cd_active_high);
}

static void sd_slot_apply_power(SDSlot *s) {
    if (!s->card_bus)
        return;

    SDBus *host_bus = SD_BUS(s->card_bus);

    if (power_input_is_on(&s->power)) {
        sdbus_reparent_card(&s->unpowered_bus, host_bus);
        return;
    }
    sdbus_reparent_card(host_bus, &s->unpowered_bus);
    if (s->card_port.endpoint)
        device_cold_reset(s->card_port.endpoint);
}

static bool sd_slot_get_inserted(Object *obj, Error **_errp) {
    return SD_SLOT(obj)->is_inserted;
}

static void sd_slot_set_inserted(Object *obj, bool is_inserted, Error **errp) {
    SDSlot *s = SD_SLOT(obj);

    if (!DEVICE(obj)->realized) {
        error_setg(errp, "the card can only be inserted or removed while the machine runs");
        return;
    }
    if (is_inserted == s->is_inserted)
        return;

    if (is_inserted && !sd_slot_reopen_snapshot(s, errp))
        return;
    if (!qdev_bus_port_bind(DEVICE(obj), "CARD", is_inserted ? s->card_bus : NULL, errp))
        return;
    s->is_inserted = is_inserted;
    sd_slot_apply_power(s);
    sd_slot_update_cd(s);
}

static void sd_slot_handle_power(PowerInput *input) {
    SDSlot *s = container_of(input, SDSlot, power);

    if (!DEVICE(s)->realized)
        return;
    sd_slot_apply_power(s);
    sd_slot_update_cd(s);
}

const PinProtocol sd_pin_protocol = {
    .name = "SD",
    .roles = (const PinRole[SD_PINS]) {
        [SD_SIGNAL_CLK] = { "CLK", SD_PIN_CARD + SD_SIGNAL_CLK, PIN_ROLE_OUTPUT, false },
        [SD_SIGNAL_CMD] = { "CMD", SD_PIN_CARD + SD_SIGNAL_CMD, PIN_ROLE_BIDIRECTIONAL, true },
        [SD_SIGNAL_DAT0] = { "DAT0", SD_PIN_CARD + SD_SIGNAL_DAT0, PIN_ROLE_BIDIRECTIONAL, true },
        [SD_SIGNAL_DAT0 + 1] = { "DAT1", SD_PIN_CARD + SD_SIGNAL_DAT0 + 1, PIN_ROLE_BIDIRECTIONAL, false },
        [SD_SIGNAL_DAT0 + 2] = { "DAT2", SD_PIN_CARD + SD_SIGNAL_DAT0 + 2, PIN_ROLE_BIDIRECTIONAL, false },
        [SD_SIGNAL_DAT0 + 3] = { "DAT3", SD_PIN_CARD + SD_SIGNAL_DAT0 + 3, PIN_ROLE_BIDIRECTIONAL, false },
        [SD_PIN_CARD + SD_SIGNAL_CLK] = { "CLK", SD_SIGNAL_CLK, PIN_ROLE_INPUT, false },
        [SD_PIN_CARD + SD_SIGNAL_CMD] = { "CMD", SD_SIGNAL_CMD, PIN_ROLE_BIDIRECTIONAL, true },
        [SD_PIN_CARD + SD_SIGNAL_DAT0] = { "DAT0", SD_SIGNAL_DAT0, PIN_ROLE_BIDIRECTIONAL, true },
        [SD_PIN_CARD + SD_SIGNAL_DAT0 + 1] = { "DAT1", SD_SIGNAL_DAT0 + 1, PIN_ROLE_BIDIRECTIONAL, false },
        [SD_PIN_CARD + SD_SIGNAL_DAT0 + 2] = { "DAT2", SD_SIGNAL_DAT0 + 2, PIN_ROLE_BIDIRECTIONAL, false },
        [SD_PIN_CARD + SD_SIGNAL_DAT0 + 3] = { "DAT3", SD_SIGNAL_DAT0 + 3, PIN_ROLE_BIDIRECTIONAL, false },
    },
    .roles_count = SD_PINS,
};

/*
 * The card stays on the first host its pins can reach, whatever the pads
 * select. Rebinding the port would recreate the card and lose its state,
 * which a pad change does not do.
 */
static void sd_slot_link(DeviceState *dev, BusState *bus, unsigned _flow) {
    SDSlot *s = SD_SLOT(dev);

    if (s->card_bus)
        return;

    s->card_bus = bus;
    if (s->is_inserted)
        qdev_bus_port_bind(dev, "CARD", bus, &error_fatal);
    sd_slot_apply_power(s);
    sd_slot_update_cd(s);
}

static void sd_slot_handle_pin(void *_opaque, int _n, int _level) {
}

static void sd_slot_init(Object *obj) {
    SDSlot *s = SD_SLOT(obj);

    s->is_inserted = true;
    qbus_init(&s->unpowered_bus, sizeof(s->unpowered_bus), TYPE_SD_BUS, DEVICE(obj), "unpowered");
    qdev_init_bus_port(DEVICE(obj), &s->card_port, "CARD", TYPE_SD_BUS, sd_slot_create_card);
    qdev_init_gpio_out_named(DEVICE(obj), &s->cd, "CD", 1);
    power_input_init(&s->power, DEVICE(obj), &sd_slot_power, sd_slot_handle_power);

    static const char *const pins[SD_SIGNALS] = { "CLK", "CMD", "DAT0", "DAT1", "DAT2", "DAT3" };
    const char *lines[SD_PINS] = { NULL };
    for (int i = 0; i < SD_SIGNALS; i++) {
        qdev_init_gpio_in_named(DEVICE(obj), sd_slot_handle_pin, pins[i], 1);
        if (i != SD_SIGNAL_CLK)
            qdev_init_gpio_out_named(DEVICE(obj), &s->pins[i], pins[i], 1);
        lines[SD_PIN_CARD + i] = pins[i];
    }
    pin_group_add_port_link(DEVICE(obj), "CARD", &sd_pin_protocol, lines, "CARD", sd_slot_link);
}

static void sd_slot_realize(DeviceState *dev, Error **_errp) {
    qemu_register_resettable(OBJECT(dev));
}

static void sd_slot_unrealize(DeviceState *dev) {
    qemu_unregister_resettable(OBJECT(dev));
}

static void sd_slot_reset(DeviceState *dev) {
    SDSlot *s = SD_SLOT(dev);

    sd_slot_apply_power(s);
    sd_slot_update_cd(s);
}

static const Property sd_slot_properties[] = {
    DEFINE_PROP_UINT32("index", SDSlot, index, 0),
    DEFINE_PROP_STRING("card-type", SDSlot, card_type),
    DEFINE_PROP_STRING("state-file", SDSlot, state_file),
    DEFINE_PROP_BOOL("cd-pull-up", SDSlot, is_cd_pull_up, false),
    DEFINE_PROP_BOOL("cd-active-high", SDSlot, is_cd_active_high, false),
};

static void sd_slot_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, sd_slot_properties);
    object_class_property_add_bool(klass, "inserted", sd_slot_get_inserted, sd_slot_set_inserted);
    object_class_property_set_description(klass, "inserted", "Whether a card is in the slot");
    device_class_set_legacy_reset(dc, sd_slot_reset);
    dc->realize = sd_slot_realize;
    dc->unrealize = sd_slot_unrealize;
}

static const TypeInfo sd_slot_info = {
    .name = TYPE_SD_SLOT,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(SDSlot),
    .instance_init = sd_slot_init,
    .class_init = sd_slot_class_init,
};

static void sd_slot_register_types(void) {
    type_register_static(&sd_slot_info);
}

type_init(sd_slot_register_types)
