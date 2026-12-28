/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/qdev.h"

#define TYPE_QCOM_STMR "qcom-stmr"

/* The frame reference counter in chips. */
uint32_t qcom_stmr_get_ref_count(DeviceState *dev);
