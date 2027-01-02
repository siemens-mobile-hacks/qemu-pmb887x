/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/error-report.h"
#include "qemu/guest-random.h"
#include "qemu/main-loop.h"
#include "qemu/module.h"
#include "qapi/error.h"
#include "qapi/qapi-type-infos-qom.h"
#include "qom/object_interfaces.h"
#include "system/system.h"
#include "hw/gsm/bts/bts.h"

#define GSM_BTS_DEFAULT_ARFCN 512
#define GSM_BTS_DEFAULT_PLMN "00101"

static bool gsm_bts_downlink_burst(
    GSMNetwork *network,
    uint16_t arfcn,
    uint32_t frame_number,
    uint8_t timeslot,
    GSMBurst *burst
) {
    GSMBts *bts = GSM_BTS(network);

    if (arfcn != bts->channel)
        return false;
    gsm_bts_l1_downlink_burst(bts, frame_number, timeslot, burst);
    return true;
}

static void gsm_bts_uplink_burst(
    GSMNetwork *network,
    uint16_t arfcn,
    uint32_t frame_number,
    uint8_t timeslot,
    const GSMUplinkBurst *burst
) {
    GSMBts *bts = GSM_BTS(network);

    if (arfcn == bts->channel)
        gsm_bts_l1_uplink_burst(bts, frame_number, timeslot, burst);
}

static ssize_t gsm_bts_receive_ethernet(NetClientState *nc, const uint8_t *frame, size_t size) {
    gsm_bts_gprs_handle_ethernet(qemu_get_nic_opaque(nc), frame, size);
    return size;
}

static NetClientInfo gsm_bts_net_info = {
    .type = NET_CLIENT_DRIVER_NIC,
    .size = sizeof(NICState),
    .receive = gsm_bts_receive_ethernet,
};

void gsm_bts_send_ethernet(GSMBts *bts, const uint8_t *frame, size_t size) {
    if (!bts->nic)
        return;

    qemu_send_packet(qemu_get_queue(bts->nic), frame, size);
    qemu_notify_event();
}

/* 43.020 4.3.1: the cell is the authentication centre of the only SIM. Returns the CKSN of the new Kc. */
uint8_t gsm_bts_create_challenge(
    GSMBts *bts,
    uint8_t rand[GSM48_RAND_BYTES],
    uint8_t sres[GSM48_SRES_BYTES],
    uint8_t kc[GSM_KC_BYTES]
) {
    qemu_guest_getrandom_nofail(rand, GSM48_RAND_BYTES);
    gsm_test_algorithm_run(bts->ki, rand, sres, kc);
    bts->cksn = (bts->cksn + 1) % GSM48_CKSN_NONE;
    return bts->cksn;
}

static void gsm_bts_connect_netdev(Notifier *notifier, void *_data) {
    GSMBts *bts = container_of(notifier, GSMBts, machine_done);
    NetClientState *peer = qemu_find_netdev(bts->netdev);

    if (!peer) {
        error_report("gsm-bts: no netdev '%s'", bts->netdev);
        exit(1);
    }
    bts->nic_conf.peers.ncs[0] = peer;
    bts->nic_conf.peers.queues = 1;
    qemu_macaddr_default_if_unset(&bts->nic_conf.macaddr);
    bts->nic = qemu_new_nic(&gsm_bts_net_info, &bts->nic_conf, TYPE_GSM_BTS, NULL, &bts->reentrancy_guard, bts);
}

static void gsm_bts_handle_peer_session(void *opaque, GSMPeerSession *session, GSMPeerService service) {
    switch (service) {
        case GSM_PEER_SMS:
            gsm_bts_smsc_handle_session(opaque, session);
            return;
        case GSM_PEER_CALL:
            gsm_bts_cc_handle_session(opaque, session);
            return;
        case GSM_PEER_MMS:
            gsm_bts_mmsc_handle_session(opaque, session);
            return;
    }
    gsm_peer_close(session);
}

static void gsm_bts_handle_peer_announced(void *opaque) {
    gsm_bts_smsc_retry(opaque);
    gsm_bts_mmsc_retry(opaque);
}

static const GSMPeerOps gsm_bts_peer_ops = {
    .opened = gsm_bts_handle_peer_session,
    .announced = gsm_bts_handle_peer_announced,
};

static bool gsm_bts_is_number(const char *text) {
    size_t digits = strspn(text, "0123456789");

    return digits > 0 && digits <= GSM_PEER_NUMBER_DIGITS_MAX && text[digits] == '\0';
}

static void gsm_bts_complete(UserCreatable *uc, Error **errp) {
    GSMBts *bts = GSM_BTS(uc);

    bts->channel = bts->arfcn | (bts->pcs1900 ? GSM_ARFCN_PCS1900 : 0);
    if (!gsm_arfcn_is_valid(bts->channel)) {
        error_setg(errp, "gsm-bts: ARFCN %u is not a %s channel", bts->arfcn,
            bts->pcs1900 ? "PCS1900" : "GSM850, GSM900, or DCS1800");
        return;
    }

    if (bts->coding_scheme < 1 || bts->coding_scheme > GSM_BTS_CODING_SCHEMES) {
        error_setg(errp, "gsm-bts: coding scheme %u, not 1 to %u", bts->coding_scheme, GSM_BTS_CODING_SCHEMES);
        return;
    }
    if (bts->ccch_timeslots < 1 || bts->ccch_timeslots > GSM_BTS_CCCH_TIMESLOTS_MAX) {
        error_setg(errp, "gsm-bts: %u CCCH timeslots, not 1 to %u", bts->ccch_timeslots, GSM_BTS_CCCH_TIMESLOTS_MAX);
        return;
    }
    if (!gsm_bts_encode_lai(bts->plmn, bts->lai)) {
        error_setg(errp, "gsm-bts: PLMN '%s' is not an MCC and MNC of 5 or 6 digits", bts->plmn);
        return;
    }
    if (!gsm_test_algorithm_parse_ki(bts->ki_text, bts->ki)) {
        error_setg(errp, "gsm-bts: ki must contain exactly 32 hex digits");
        return;
    }
    if (bts->gsmtap && !gsm_bts_open_gsmtap(bts, errp))
        return;

    if (bts->netdev) {
        bts->machine_done.notify = gsm_bts_connect_netdev;
        qemu_add_machine_init_done_notifier(&bts->machine_done);
    }
    bts->subscriber.tmsi = GSM48_TMSI_NONE;
    bts->subscriber.new_tmsi = GSM48_TMSI_NONE;
    if (bts->number && !gsm_bts_is_number(bts->number)) {
        error_setg(errp, "gsm-bts: number '%s' is not 1 to %u digits", bts->number, GSM_PEER_NUMBER_DIGITS_MAX);
        return;
    }
    bts->peer = gsm_peer_new(bts->lan, &gsm_bts_peer_ops, bts, errp);
    if (!bts->peer)
        return;
    if (!gsm_bts_http_init(bts, errp))
        return;
    gsm_bts_rr_init(bts);
    gsm_bts_cc_init(bts);
    gsm_bts_services_init(bts);
    gsm_bts_ussd_init(bts);
    gsm_bts_smsc_init(bts);
    gsm_bts_mmsc_init(bts);
    gsm_bts_nat_init(bts);
    gsm_bts_wtp_init(bts);
    gsm_bts_wsp_init(bts);
    gsm_bts_gprs_init(bts);
}

static char *gsm_bts_get_netdev(Object *obj, Error **_errp) {
    return g_strdup(GSM_BTS(obj)->netdev);
}

static void gsm_bts_set_netdev(Object *obj, const char *value, Error **_errp) {
    GSMBts *bts = GSM_BTS(obj);

    g_free(bts->netdev);
    bts->netdev = g_strdup(value);
}

static char *gsm_bts_get_lan(Object *obj, Error **_errp) {
    return g_strdup(GSM_BTS(obj)->lan);
}

static void gsm_bts_set_lan(Object *obj, const char *value, Error **_errp) {
    GSMBts *bts = GSM_BTS(obj);

    g_free(bts->lan);
    bts->lan = g_strdup(value);
}

static char *gsm_bts_get_number(Object *obj, Error **_errp) {
    return g_strdup(GSM_BTS(obj)->number);
}

static void gsm_bts_set_number(Object *obj, const char *value, Error **_errp) {
    GSMBts *bts = GSM_BTS(obj);

    g_free(bts->number);
    bts->number = g_strdup(value);
}

static char *gsm_bts_get_plmn(Object *obj, Error **_errp) {
    return g_strdup(GSM_BTS(obj)->plmn);
}

static void gsm_bts_set_plmn(Object *obj, const char *value, Error **_errp) {
    GSMBts *bts = GSM_BTS(obj);

    g_free(bts->plmn);
    bts->plmn = g_strdup(value);
}

static int gsm_bts_get_cipher(Object *obj, Error **_errp) {
    return GSM_BTS(obj)->cipher;
}

static void gsm_bts_set_cipher(Object *obj, int value, Error **_errp) {
    GSM_BTS(obj)->cipher = value;
}

static char *gsm_bts_get_ki(Object *obj, Error **_errp) {
    return g_strdup(GSM_BTS(obj)->ki_text);
}

static void gsm_bts_set_ki(Object *obj, const char *value, Error **_errp) {
    GSMBts *bts = GSM_BTS(obj);

    g_free(bts->ki_text);
    bts->ki_text = g_strdup(value);
}

static char *gsm_bts_get_gsmtap(Object *obj, Error **_errp) {
    return g_strdup(GSM_BTS(obj)->gsmtap);
}

static void gsm_bts_set_gsmtap(Object *obj, const char *value, Error **_errp) {
    GSMBts *bts = GSM_BTS(obj);

    g_free(bts->gsmtap);
    bts->gsmtap = g_strdup(value);
}

static bool gsm_bts_get_pcs1900(Object *obj, Error **_errp) {
    return GSM_BTS(obj)->pcs1900;
}

static void gsm_bts_set_pcs1900(Object *obj, bool value, Error **_errp) {
    GSM_BTS(obj)->pcs1900 = value;
}

static bool gsm_bts_get_provisioning(Object *obj, Error **_errp) {
    return GSM_BTS(obj)->sends_provisioning;
}

static void gsm_bts_set_provisioning(Object *obj, bool value, Error **_errp) {
    GSM_BTS(obj)->sends_provisioning = value;
}

static void gsm_bts_instance_init(Object *obj) {
    GSMBts *bts = GSM_BTS(obj);

    bts->gsmtap_fd = -1;
    bts->arfcn = GSM_BTS_DEFAULT_ARFCN;
    bts->plmn = g_strdup(GSM_BTS_DEFAULT_PLMN);
    bts->ccch_timeslots = 1;
    bts->coding_scheme = GSM_BTS_CODING_SCHEMES;
    bts->ki_text = g_strdup(GSM_TEST_ALGORITHM_DEFAULT_KI);
    object_property_add_uint16_ptr(obj, "arfcn", &bts->arfcn, OBJ_PROP_FLAG_READWRITE);
    object_property_add_uint8_ptr(obj, "lu-reject-cause", &bts->lu_reject_cause, OBJ_PROP_FLAG_READWRITE);
    object_property_add_uint8_ptr(obj, "attach-reject-cause", &bts->attach_reject_cause, OBJ_PROP_FLAG_READWRITE);
    object_property_add_uint8_ptr(obj, "access-reject-count", &bts->access_reject_count, OBJ_PROP_FLAG_READWRITE);
    object_property_add_uint8_ptr(obj, "ccch-timeslots", &bts->ccch_timeslots, OBJ_PROP_FLAG_READWRITE);
    object_property_add_uint8_ptr(obj, "coding-scheme", &bts->coding_scheme, OBJ_PROP_FLAG_READWRITE);
}

static void gsm_bts_instance_finalize(Object *obj) {
    GSMBts *bts = GSM_BTS(obj);

    if (bts->peer)
        gsm_peer_free(bts->peer);
    gsm_bts_wsp_cleanup(bts);
    gsm_bts_wtp_cleanup(bts);
    gsm_bts_http_cleanup(bts);
    gsm_bts_gprs_cleanup(bts);
    gsm_bts_nat_cleanup(bts);
    gsm_bts_mmsc_cleanup(bts);
    gsm_bts_smsc_cleanup(bts);
    gsm_bts_ussd_cleanup(bts);
    gsm_bts_cc_cleanup(bts);
    gsm_bts_rr_cleanup(bts);
    if (bts->machine_done.notify)
        qemu_remove_machine_init_done_notifier(&bts->machine_done);
    if (bts->nic)
        qemu_del_nic(bts->nic);
    if (bts->gsmtap_fd >= 0)
        close(bts->gsmtap_fd);
    g_free(bts->netdev);
    g_free(bts->lan);
    g_free(bts->number);
    g_free(bts->gsmtap);
    g_free(bts->plmn);
    g_free(bts->ki_text);
}

static void gsm_bts_class_init(ObjectClass *klass, const void *_data) {
    GSMNetworkClass *network_class = GSM_NETWORK_CLASS(klass);
    UserCreatableClass *ucc = USER_CREATABLE_CLASS(klass);

    network_class->downlink_burst = gsm_bts_downlink_burst;
    network_class->uplink_burst = gsm_bts_uplink_burst;
    ucc->complete = gsm_bts_complete;
    object_class_property_add_str(klass, "netdev", gsm_bts_get_netdev, gsm_bts_set_netdev);
    object_class_property_add_str(klass, "lan", gsm_bts_get_lan, gsm_bts_set_lan);
    object_class_property_add_str(klass, "number", gsm_bts_get_number, gsm_bts_set_number);
    object_class_property_add_str(klass, "gsmtap", gsm_bts_get_gsmtap, gsm_bts_set_gsmtap);
    object_class_property_add_str(klass, "plmn", gsm_bts_get_plmn, gsm_bts_set_plmn);
    object_class_property_add_enum(klass, "cipher", "GsmBtsCipher", &GsmBtsCipher_type_info,
        gsm_bts_get_cipher, gsm_bts_set_cipher);
    object_class_property_add_str(klass, "ki", gsm_bts_get_ki, gsm_bts_set_ki);
    object_class_property_add_bool(klass, "pcs1900", gsm_bts_get_pcs1900, gsm_bts_set_pcs1900);
    object_class_property_add_bool(klass, "provisioning", gsm_bts_get_provisioning, gsm_bts_set_provisioning);
}

static const TypeInfo gsm_bts_info = {
    .name              = TYPE_GSM_BTS,
    .parent            = TYPE_OBJECT,
    .instance_size     = sizeof(GSMBts),
    .instance_init     = gsm_bts_instance_init,
    .instance_finalize = gsm_bts_instance_finalize,
    .class_init        = gsm_bts_class_init,
    .interfaces        = (const InterfaceInfo[]) {
        { TYPE_GSM_NETWORK },
        { TYPE_USER_CREATABLE },
        { NULL },
    },
};

static void gsm_bts_register_types(void) {
    type_register_static(&gsm_bts_info);
}

type_init(gsm_bts_register_types)
