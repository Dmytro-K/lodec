// SPDX-License-Identifier: BSD-2-Clause
// Copyright (c) 2026, Dmytro-K

#pragma once

#ifndef UTIL_H
#define UTIL_H

/** Return the number of elements in a compile-time array. */
#define ARR_SIZE(arr) (sizeof(arr) / sizeof(*arr))

/** Return the last element of a non-empty compile-time array. */
#define GET_LAST(arr) (arr[ARR_SIZE(arr) - 1])

#endif  // UTIL_H
