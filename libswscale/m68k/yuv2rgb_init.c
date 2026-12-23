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
#include "libswscale/swscale_internal.h"

/* two lines of 2 * pairs pixels */
void ff_yuv420_rgb24_m68k(uint8_t *dst1, uint8_t *dst2,
                          const uint8_t *y1, const uint8_t *y2,
                          const uint8_t *u, const uint8_t *v, int pairs,
                          uint8_t **rv, uint8_t **gu, int *gv, uint8_t **bu);

static int yuv420_rgb24(SwsContext *c, const uint8_t *src[], int stride[],
                        int slice_y, int slice_h, uint8_t *dst[],
                        int dst_stride[])
{
    uint8_t *d = dst[0] + slice_y * dst_stride[0];
    int y;

    for (y = 0; y < slice_h; y += 2) {
        ff_yuv420_rgb24_m68k(d, d + dst_stride[0],
                             src[0] + y * stride[0],
                             src[0] + (y + 1) * stride[0],
                             src[1] + (y >> 1) * stride[1],
                             src[2] + (y >> 1) * stride[2], c->dstW >> 1,
                             c->table_rV + YUVRGB_TABLE_HEADROOM,
                             c->table_gU + YUVRGB_TABLE_HEADROOM,
                             c->table_gV + YUVRGB_TABLE_HEADROOM,
                             c->table_bU + YUVRGB_TABLE_HEADROOM);
        d += 2 * dst_stride[0];
    }
    return slice_h;
}

av_cold SwsFunc ff_yuv2rgb_init_m68k(SwsContext *c)
{
    if (c->srcFormat == AV_PIX_FMT_YUV420P && c->dstFormat == AV_PIX_FMT_RGB24)
        return yuv420_rgb24;
    return NULL;
}
