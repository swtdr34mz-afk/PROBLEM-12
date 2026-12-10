/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* PROBLEM 12's factory programs: made here in code (Presets.cpp), each from the BASIC PATCH with what it changes */
#pragma once
#include "Params.h"

namespace pt
{
constexpr int NLEGACY = 20;   /* the old bank: kept for players who had it (Programs/Legacy) */
extern const Program LEGACY[NLEGACY];
/* the factory: the INIT PATCH and three SIGNATURE sounds to learn from (Analog Heaven (pad), Brass Section 12 (poly), Tectonic FM Bass (bass)) - the rest is the player's to make */
constexpr int NFACTORY = 4;
extern const Program FACTORY[NFACTORY];
} // namespace pt
