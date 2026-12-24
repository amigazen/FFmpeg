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

#include "libavutil/attributes.h"
#include "libavcodec/hpeldsp.h"

#define FUNCS(name) \
void ff_ ## name ## _x2_m68k(uint8_t *, const uint8_t *, ptrdiff_t, int); \
void ff_ ## name ## _y2_m68k(uint8_t *, const uint8_t *, ptrdiff_t, int); \
void ff_ ## name ## _xy2_m68k(uint8_t *, const uint8_t *, ptrdiff_t, int)

void ff_put_pixels16_m68k(uint8_t *, const uint8_t *, ptrdiff_t, int);
void ff_avg_pixels16_m68k(uint8_t *, const uint8_t *, ptrdiff_t, int);
void ff_put_pixels8_m68k(uint8_t *, const uint8_t *, ptrdiff_t, int);
void ff_avg_pixels8_m68k(uint8_t *, const uint8_t *, ptrdiff_t, int);

FUNCS(put_pixels16);
FUNCS(put_no_rnd_pixels16);
FUNCS(avg_pixels16);
FUNCS(put_pixels8);
FUNCS(put_no_rnd_pixels8);
FUNCS(avg_pixels8);

#define SET(tab, i, whole, name)                        \
    c->tab ## _pixels_tab[i][0] = ff_ ## whole ## _m68k;    \
    c->tab ## _pixels_tab[i][1] = ff_ ## name ## _x2_m68k;  \
    c->tab ## _pixels_tab[i][2] = ff_ ## name ## _y2_m68k;  \
    c->tab ## _pixels_tab[i][3] = ff_ ## name ## _xy2_m68k

av_cold void ff_hpeldsp_init_m68k(HpelDSPContext *c, int flags)
{
    SET(put,        0, put_pixels16, put_pixels16);
    SET(put,        1, put_pixels8,  put_pixels8);
    SET(put_no_rnd, 0, put_pixels16, put_no_rnd_pixels16);
    SET(put_no_rnd, 1, put_pixels8,  put_no_rnd_pixels8);
    SET(avg,        0, avg_pixels16, avg_pixels16);
    SET(avg,        1, avg_pixels8,  avg_pixels8);
}
