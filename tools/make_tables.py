#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Dmytro-K
"""Print the constant tables and multipliers of src/adlns*.c and src/lns*.c."""

import math


def print_rows(values):
    for i in range(0, len(values), 8):
        print("    " + " ".join(f"{value}u," for value in values[i : i + 8]))


def adlns8_levels():
    """Every eighth level 16 * (17/16)^n in Q17.15, integer math only."""
    guard = 25
    zero = 16 << (15 + guard)

    def rounded(level):
        return (level + (1 << (guard - 1))) >> guard

    low = []
    level = zero
    for _ in range(8):
        for _ in range(8):
            level = level * 16 // 17
        low.insert(0, rounded(level))

    high = []
    level = zero
    for _ in range(144 // 8 + 1):
        high.append(rounded(level))
        for _ in range(8):
            level += level >> 4
    return low, high


def math_tables(segments=128, scale=1 << 19):
    """Differences of log2(1 + x) and 2^x - 1 from x in Q19.

    Half of the largest interpolation error is added to the inner entries, so the
    error of linear interpolation is centered around zero.
    """
    log2_table = []
    exp2_table = []
    for i in range(segments + 1):
        x = i / segments
        log2_center = 0.0
        exp2_center = 0.0
        if 0 < i < segments:
            middle = 1 + x + 0.5 / segments
            log2_center = 1 / (math.log(2) * middle**2 * 16 * segments**2)
            exp2_center = math.log(2) ** 2 * 2**x / (16 * segments**2)
        log2_table.append(math.floor((math.log2(1 + x) - x + log2_center) * scale + 0.5))
        exp2_table.append(math.floor((x - (2**x - 1) + exp2_center) * scale + 0.5))
    return log2_table, exp2_table


def scaled(value):
    """Round a positive number to 31 bits; also return the number of fractional bits."""
    shift = 31 - math.frexp(value)[1]
    return math.floor(math.ldexp(value, shift) + 0.5), shift


low_levels, high_levels = adlns8_levels()
print("adlns8 level_lut, below 16:")
print_rows(low_levels)
print("adlns8 level_lut, from 16:")
print_rows(high_levels)

for name, linear, scale in (
    ("level8_lut", 64, 1 << 8),
    ("level6_lut", 16, 1 << 10),
    ("level5_lut", 8, 1 << 10),
):
    print(f"adlns_scaled {name}:")
    print_rows(
        [
            math.floor(linear * (1 + 1 / linear) ** n * scale + 0.5)
            for n in range(1, linear)
        ]
    )

for name, log2_base in (
    ("lns8", math.log2(9 / 8)),
    ("lns16", math.log1p(2**-12) * 13 / 10 / math.log(2)),
):
    to_exponent, to_exponent_shift = scaled(1 / log2_base)
    to_log2, to_log2_shift = scaled(log2_base)
    print(f"{name} base:")
    print(f"    .to_exponent = {to_exponent}u,")
    print(f"    .to_log2 = {to_log2}u,")
    print(f"    .to_exponent_shift = {to_exponent_shift}u,")
    print(f"    .to_log2_shift = {to_log2_shift}u,")

for name, table in zip(("lns_log2_lut", "lns_exp2_lut"), math_tables()):
    print(f"{name}:")
    print_rows(table)
