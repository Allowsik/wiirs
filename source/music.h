#ifndef WRS_MUSIC_H
#define WRS_MUSIC_H

#include <stdint.h>

enum { MUSIC_TRACKS=3, MUSIC_RATE=8000 };
typedef struct {
    const char *title;
    const int8_t *samples;
    unsigned length;
} MusicTrack;

extern const MusicTrack music_tracks[MUSIC_TRACKS];

#endif
