#ifndef WRS_GX_TILES_H
#define WRS_GX_TILES_H

#include "scene.h"
#include <string.h>

enum { GX_TILE_EDGE=4, GX_BAND_PIXELS=WIDTH*GX_TILE_EDGE };
_Static_assert(WIDTH%GX_TILE_EDGE==0 && HEIGHT%GX_TILE_EDGE==0,
               "RGB565 framebuffer dimensions must fit whole GX tiles");

/* Update a four-row band only when its linear pixels change. */
static inline bool gx_update_band(const uint16_t *src, uint16_t *previous,
                                  uint16_t *tiles, bool first_frame)
{
    const unsigned bytes=GX_BAND_PIXELS*sizeof(*src);
    if (!first_frame && memcmp(src,previous,bytes)==0)
        return false;

    memcpy(previous,src,bytes);
    for (unsigned x=0;x<WIDTH;x+=GX_TILE_EDGE) {
        memcpy(tiles,src+x,8);
        memcpy(tiles+4,src+WIDTH+x,8);
        memcpy(tiles+8,src+2*WIDTH+x,8);
        memcpy(tiles+12,src+3*WIDTH+x,8);
        tiles+=16;
    }
    return true;
}

#endif
