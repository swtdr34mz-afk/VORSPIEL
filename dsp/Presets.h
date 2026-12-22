/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (VORSPIEL) */
/* The factory programs: the INIT PATCH and three SIGNATURE sounds to learn from (a poly, a pad, a bass). No
 * manufacturer's programs: the players make their own and share them on Discord. */
#pragma once
#include "Params.h"

namespace vs
{
constexpr int NFACTORY = 4;
extern Program FACTORY[NFACTORY];
void makeFactory();
} // namespace vs
