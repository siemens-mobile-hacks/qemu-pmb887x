/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/base-soc.h"

DeviceState *base_soc_find_module(BaseSoc *soc, const char *name) {
    return (DeviceState *) object_dynamic_cast(object_resolve_path_component(OBJECT(soc), name), TYPE_DEVICE);
}

DeviceState *base_soc_find_dedicated_pin(BaseSoc *soc, const char *name, const char **line) {
    BaseSocClass *klass = BASE_SOC_GET_CLASS(soc);
    return klass->find_dedicated_pin ? klass->find_dedicated_pin(soc, name, line) : NULL;
}

static void base_soc_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->user_creatable = false;
}

static const TypeInfo base_soc_types[] = {
    {
        .name = TYPE_BASE_SOC,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(BaseSoc),
        .class_size = sizeof(BaseSocClass),
        .class_init = base_soc_class_init,
        .abstract = true,
    },
};

DEFINE_TYPES(base_soc_types)
