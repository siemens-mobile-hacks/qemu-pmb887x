/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-ms.h"
#include "l1/l1.h"
#include "hw/gsm/lapdm.h"
#include "rr/rr.h"
#include "mm/mm.h"
#include "sms/sms.h"
#include "ss/ss.h"
#include "cc/cc.h"
#include "gprs/rlcmac.h"
#include "gprs/llc.h"
#include "gprs/sndcp.h"
#include "gprs/gmm.h"
#include "gprs/sm.h"

/*
 * GSMMs: the layers of the stack. Each layer keeps its state here and calls
 * the next layer up or down by function; nothing is queued between them.
 */
struct GSMMs {
    GSMNetwork *network;
    const GSMMsOps *ops;
    void *opaque;
    DebugChannel dbg;
    bool is_started;
    GSMMsSubscriber subscriber;

    GSMMsL1 l1;
    GSMMsLapdm lapdm;
    GSMMsRr rr;
    GSMMsMm mm;
    GSMMsSms sms;
    GSMMsSs ss;
    GSMMsCc cc;
    GSMMsRlcmac rlcmac;
    GSMMsLlc llc;
    GSMMsSndcp sndcp;
    GSMMsGmm gmm;
    GSMMsSm sm;
};
