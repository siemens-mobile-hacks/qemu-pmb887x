/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "qom/object_interfaces.h"
#include "hw/gsm/gsm-network.h"

#define TYPE_GSM_CELLS "gsm-cells"
#define GSM_CELLS_MAX 8

OBJECT_DECLARE_SIMPLE_TYPE(GSMCells, GSM_CELLS)

/**
 * GSMCells: the air of several networks at once, such as cells of different operators; each network transmits and
 * receives only on its own channels, so a burst goes to the network whose channel it is on.
 */
struct GSMCells {
    Object parent_obj;
    Object *networks[GSM_CELLS_MAX];
};

static bool gsm_cells_downlink_burst(
    GSMNetwork *network,
    uint16_t arfcn,
    uint32_t frame_number,
    uint8_t timeslot,
    GSMBurst *burst
) {
    GSMCells *cells = GSM_CELLS(network);

    for (size_t i = 0; i < GSM_CELLS_MAX && cells->networks[i]; i++) {
        GSMNetwork *cell = GSM_NETWORK(cells->networks[i]);
        if (GSM_NETWORK_GET_CLASS(cell)->downlink_burst(cell, arfcn, frame_number, timeslot, burst))
            return true;
    }
    return false;
}

static void gsm_cells_uplink_burst(
    GSMNetwork *network,
    uint16_t arfcn,
    uint32_t frame_number,
    uint8_t timeslot,
    const GSMUplinkBurst *burst
) {
    GSMCells *cells = GSM_CELLS(network);

    for (size_t i = 0; i < GSM_CELLS_MAX && cells->networks[i]; i++) {
        GSMNetwork *cell = GSM_NETWORK(cells->networks[i]);
        GSMNetworkClass *cell_class = GSM_NETWORK_GET_CLASS(cell);
        if (cell_class->uplink_burst)
            cell_class->uplink_burst(cell, arfcn, frame_number, timeslot, burst);
    }
}

static void gsm_cells_uplink_complete(GSMNetwork *network, uint32_t frame_number) {
    GSMCells *cells = GSM_CELLS(network);

    for (size_t i = 0; i < GSM_CELLS_MAX && cells->networks[i]; i++) {
        GSMNetwork *cell = GSM_NETWORK(cells->networks[i]);
        GSMNetworkClass *cell_class = GSM_NETWORK_GET_CLASS(cell);
        if (cell_class->uplink_complete)
            cell_class->uplink_complete(cell, frame_number);
    }
}

/* The networks fill network0 upwards without gaps; the first empty link ends the list. */
static void gsm_cells_complete(UserCreatable *uc, Error **errp) {
    GSMCells *cells = GSM_CELLS(uc);

    if (!cells->networks[0]) {
        error_setg(errp, "gsm-cells: network0 is required");
        return;
    }
    for (size_t i = 1; i + 1 < GSM_CELLS_MAX; i++) {
        if (!cells->networks[i] && cells->networks[i + 1]) {
            error_setg(errp, "gsm-cells: network%zu is set but network%zu is not", i + 1, i);
            return;
        }
    }
}

static void gsm_cells_init(Object *obj) {
    GSMCells *cells = GSM_CELLS(obj);

    for (size_t i = 0; i < GSM_CELLS_MAX; i++) {
        g_autofree char *name = g_strdup_printf("network%zu", i);
        object_property_add_link(obj, name, TYPE_GSM_NETWORK, &cells->networks[i], object_property_allow_set_link,
            OBJ_PROP_LINK_STRONG);
    }
}

static void gsm_cells_class_init(ObjectClass *klass, const void *_data) {
    GSMNetworkClass *network_class = GSM_NETWORK_CLASS(klass);
    UserCreatableClass *creatable_class = USER_CREATABLE_CLASS(klass);

    network_class->downlink_burst = gsm_cells_downlink_burst;
    network_class->uplink_burst = gsm_cells_uplink_burst;
    network_class->uplink_complete = gsm_cells_uplink_complete;
    creatable_class->complete = gsm_cells_complete;
}

static const TypeInfo gsm_cells_info = {
    .name           = TYPE_GSM_CELLS,
    .parent         = TYPE_OBJECT,
    .instance_size  = sizeof(GSMCells),
    .instance_init  = gsm_cells_init,
    .class_init     = gsm_cells_class_init,
    .interfaces     = (const InterfaceInfo[]) {
        { TYPE_GSM_NETWORK },
        { TYPE_USER_CREATABLE },
        { NULL },
    },
};

static void gsm_cells_register_types(void) {
    type_register_static(&gsm_cells_info);
}

type_init(gsm_cells_register_types)
