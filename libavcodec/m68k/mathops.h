/*
 * This file is part of FFmpeg.
 *
 * FFmpeg is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * FFmpeg is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with FFmpeg; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

/*
 * AC calls a helper for a 64-bit shift but multiplies 32x32 -> 64 with one
 * muls.l, so take the two halves of the product and shift them as 32 bits.
 */

#ifndef AVCODEC_M68K_MATHOPS_H
#define AVCODEC_M68K_MATHOPS_H

#include <stdint.h>
#include "libavutil/attributes.h"

#define MULH MULH
static av_always_inline av_const int MULH(int a, int b)
{
    return ((int64_t)a * b) >> 32;
}

/* s from 1 to 31 */
#define MULL MULL
static av_always_inline av_const int MULL(int a, int b, unsigned s)
{
    return ((unsigned)a * (unsigned)b >> s) |
           ((unsigned)MULH(a, b) << (32 - s));
}

#endif /* AVCODEC_M68K_MATHOPS_H */
