#include "music.h"

_Alignas(32) static const int8_t wczuta_pcm[]={
#include "wczuta_pcm.inc"
};
_Alignas(32) static const int8_t piwna_konsternacja_pcm[]={
#include "piwna_konsternacja_pcm.inc"
};
_Alignas(32) static const int8_t se_jezdze_pcm[]={
#include "se_jezdze_pcm.inc"
};

const MusicTrack music_tracks[MUSIC_TRACKS]={
    {"WCZUTA",wczuta_pcm,sizeof wczuta_pcm},
    {"PIWNA KONSTERNACJA",piwna_konsternacja_pcm,sizeof piwna_konsternacja_pcm},
    {"SE JEZDZE",se_jezdze_pcm,sizeof se_jezdze_pcm}
};
