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
#include "libavcodec/avcodec.h"
#include "libavcodec/idctdsp.h"
#include "libavcodec/simple_idct.h"

void ff_simple_idct_put_m68k(uint8_t *dest, ptrdiff_t line_size, int16_t *block);
void ff_simple_idct_add_m68k(uint8_t *dest, ptrdiff_t line_size, int16_t *block);
void ff_simple_idct_m68k(int16_t *block);
void ff_fast_idct_put_m68k(uint8_t *dest, ptrdiff_t line_size, int16_t *block);
void ff_fast_idct_add_m68k(uint8_t *dest, ptrdiff_t line_size, int16_t *block);
void ff_fast_idct_m68k(int16_t *block);

av_cold void ff_idctdsp_init_m68k(IDCTDSPContext *c, AVCodecContext *avctx,
                                  unsigned high_bit_depth)
{
    if (c->idct == ff_simple_idct_int16_8bit) {
        if (avctx->idct_algo == FF_IDCT_FASTM68K) {
            c->idct_put = ff_fast_idct_put_m68k;
            c->idct_add = ff_fast_idct_add_m68k;
            c->idct     = ff_fast_idct_m68k;
        } else {
            c->idct_put = ff_simple_idct_put_m68k;
            c->idct_add = ff_simple_idct_add_m68k;
            c->idct     = ff_simple_idct_m68k;
        }
    }
}
