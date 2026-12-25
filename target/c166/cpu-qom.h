/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef C166_CPU_QOM_H
#define C166_CPU_QOM_H

#include "hw/core/cpu.h"

#define TYPE_C166_CPU "c166-cpu"

OBJECT_DECLARE_CPU_TYPE(C166CPU, C166CPUClass, C166_CPU)

#define C166_CPU_TYPE_SUFFIX "-" TYPE_C166_CPU
#define C166_CPU_TYPE_NAME(name) (name C166_CPU_TYPE_SUFFIX)

#endif
