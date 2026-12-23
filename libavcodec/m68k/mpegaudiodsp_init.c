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
#include "libavcodec/mpegaudiodsp.h"

void ff_mpadsp_apply_window_m68k(int32_t *synth_buf, int32_t *window,
                                 int *dither_state, int16_t *samples,
                                 ptrdiff_t incr);
void ff_dct32_m68k(int *out, const int *tab);

av_cold void ff_mpadsp_init_m68k(MPADSPContext *s)
{
    s->apply_window_fixed = ff_mpadsp_apply_window_m68k;
    s->dct32_fixed        = ff_dct32_m68k;
}
