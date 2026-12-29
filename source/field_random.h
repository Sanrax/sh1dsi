// SPDX-License-Identifier: GPL-3.0-only
// Adapted from main/rng.c, Copyright (C) 2026 shdecompilations.
#ifndef SH1_FIELD_RANDOM_H
#define SH1_FIELD_RANDOM_H

#include <stdint.h>

// Rng_Rand32. Keep the stream with the simulation that owns the draws.
static inline uint32_t fieldRandomNext(uint32_t *state)
{
    *state = *state*1664525u + 1013904223u;
    return *state;
}

#endif
