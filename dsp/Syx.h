/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PROBLEM 12) */
/* Prophet 12 SysEx: its programs in and out.
 *
 * A Prophet 12 program travels as F0 01 2A 02 <bank> <program> <1171 bytes> F7 (a program dump; a bank or "all banks"
 * file is many of them one after the other) or F0 01 2A 03 <1171 bytes> F7 (the edit buffer). The 1171 bytes are
 * 1024 bytes packed seven to eight (each group of seven led by a byte of their top bits). The 1024 bytes are the
 * program's parameters at their NRPN numbers (the manual's appendix D): layer A from 0, layer B from 512, the name
 * at 480 (and 992), split point and A/B mode only in layer A's part. */
#pragma once
#include "Params.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace pt
{
/* every Prophet 12 program in the bytes (a .syx file's): appended to out; the number found */
int sysexToPrograms(const uint8_t *data, size_t size, std::vector<Program> &out, std::vector<int> *banks = nullptr);
/* (banks: each program's bank 0-7 from its dump; -1 for an edit buffer) */
/* the program as a Prophet 12 edit buffer dump (editBuffer) or a program dump to bank / program */
std::vector<uint8_t> programToSysex(const Program &p, bool editBuffer = true, int bank = 0, int program = 0);
/* (the parts, for the tests) */
void programToRaw(const Program &p, uint8_t raw[1024]);
void rawToProgram(const uint8_t raw[1024], Program &p);
} // namespace pt
