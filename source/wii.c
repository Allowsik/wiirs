#include "scene.h"
#include "gx_tiles.h"
#include "music.h"

#include <asndlib.h>
#include <gccore.h>
#include <malloc.h>
#include <ogc/conf.h>
#include <ogc/lwp_watchdog.h>
#include <stdlib.h>
#include <wiiuse/wpad.h>

static void *buffers[2];
static GXRModeObj *mode;
static GXTexObj texture;
static unsigned back;
static uint16_t frame[WIDTH*HEIGHT] ATTRIBUTE_ALIGN(32);
static uint16_t tiles[WIDTH*HEIGHT] ATTRIBUTE_ALIGN(32);
static uint16_t previous_frame[WIDTH*HEIGHT] ATTRIBUTE_ALIGN(32);
static bool first_frame=true;
static bool wpad_ready;
static bool play_music(int track)
{
    ASND_StopVoice(0);
    if (!track)
        return true;
    const MusicTrack *song=&music_tracks[track-1];
    return ASND_SetInfiniteVoice(0,VOICE_MONO_8BIT,MUSIC_RATE,0,(void *)song->samples,
                                song->length,175,175)==SND_OK;
}

static void setup_video(void)
{
    VIDEO_Init();
    mode = VIDEO_GetPreferredMode(NULL);
    for (unsigned i=0; i<2; i++)
        buffers[i] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode));
    VIDEO_Configure(mode);
    VIDEO_SetNextFramebuffer(buffers[0]);
    VIDEO_SetBlack(false);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (mode->viTVMode & VI_NON_INTERLACE)
        VIDEO_WaitVSync();

    GX_Init(memalign(32,256*1024),256*1024);
    GX_SetCopyClear((GXColor){0,0,0,255},0x00ffffff);
    GX_SetViewport(0,0,mode->fbWidth,mode->efbHeight,0,1);
    GX_SetScissor(0,0,mode->fbWidth,mode->efbHeight);
    GX_SetDispCopySrc(0,0,mode->fbWidth,mode->efbHeight);
    GX_SetDispCopyYScale(GX_GetYScaleFactor(mode->efbHeight,mode->xfbHeight));
    GX_SetDispCopyDst(mode->fbWidth,mode->xfbHeight);
    GX_SetCopyFilter(mode->aa,mode->sample_pattern,GX_FALSE,mode->vfilter);
    GX_SetFieldMode(mode->field_rendering,((mode->viHeight==2*mode->xfbHeight) ? GX_ENABLE : GX_DISABLE));
    GX_SetPixelFmt(GX_PF_RGB8_Z24,GX_ZC_LINEAR);
    GX_SetZMode(GX_FALSE,GX_ALWAYS,GX_FALSE);
    GX_SetCullMode(GX_CULL_NONE);
    GX_SetNumChans(1);
    GX_SetNumTevStages(1);
    GX_SetNumTexGens(1);
    GX_SetTexCoordGen(GX_TEXCOORD0,GX_TG_MTX2x4,GX_TG_TEX0,GX_IDENTITY);
    GX_SetTevOrder(GX_TEVSTAGE0,GX_TEXCOORD0,GX_TEXMAP0,GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0,GX_REPLACE);
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS,GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0,GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0,GX_VA_POS,GX_POS_XYZ,GX_F32,0);
    GX_SetVtxAttrFmt(GX_VTXFMT0,GX_VA_TEX0,GX_TEX_ST,GX_F32,0);
    Mtx identity;
    guMtxIdentity(identity);
    GX_LoadPosMtxImm(identity,GX_PNMTX0);
    GX_SetCurrentMtx(GX_PNMTX0);
    Mtx44 projection;
    guOrtho(projection,0,HEIGHT,0,WIDTH,0,10);
    GX_LoadProjectionMtx(projection,GX_ORTHOGRAPHIC);
    GX_InitTexObj(&texture,tiles,WIDTH,HEIGHT,GX_TF_RGB565,GX_CLAMP,GX_CLAMP,GX_FALSE);
    GX_InitTexObjFilterMode(&texture,GX_NEAR,GX_NEAR);
    GX_LoadTexObj(&texture,GX_TEXMAP0);
}

static void vertex(float x,float y,float u,float v)
{
    GX_Position3f32(x,y,-1);
    GX_TexCoord2f32(u,v);
}

static void present(bool wide)
{
    bool texture_changed=false;
    unsigned dirty_start=WIDTH*HEIGHT;
    for (unsigned i=0;i<=WIDTH*HEIGHT;i+=GX_BAND_PIXELS) {
        if (i<WIDTH*HEIGHT && gx_update_band(frame+i,previous_frame+i,tiles+i,first_frame)) {
            if (dirty_start==WIDTH*HEIGHT)
                dirty_start=i;
        } else if (dirty_start!=WIDTH*HEIGHT) {
            DCFlushRange(tiles+dirty_start,(i-dirty_start)*sizeof(*tiles));
            dirty_start=WIDTH*HEIGHT;
            texture_changed=true;
        }
    }
    first_frame=false;
    if (!texture_changed) {
        VIDEO_WaitVSync();
        return;
    }
    GX_InvalidateTexAll();
    const float top = wide ? 0 : HEIGHT*.125f, bottom = HEIGHT-top;
    GX_Begin(GX_QUADS,GX_VTXFMT0,4);
    vertex(0,top,0,0);
    vertex(WIDTH,top,1,0);
    vertex(WIDTH,bottom,1,1);
    vertex(0,bottom,0,1);
    GX_End();
    back ^= 1;
    GX_CopyDisp(buffers[back],GX_TRUE);
    GX_DrawDone();
    VIDEO_SetNextFramebuffer(buffers[back]);
    VIDEO_Flush();
    VIDEO_WaitVSync();
}

int main(void)
{
    setup_video();
    ASND_Init();
    ASND_Pause(0);
    PAD_Init();
    wpad_ready = WPAD_Init() >= 0;
    const bool wide = CONF_GetAspectRatio() == CONF_ASPECT_16_9;
    Game game;
    game_init(&game);
    u64 previous = gettime();
    while (true) {
        PAD_ScanPads();
        if (wpad_ready)
            WPAD_ScanPads();
        u16 ph = PAD_ButtonsHeld(0), pd = PAD_ButtonsDown(0);
        u32 wh = wpad_ready ? WPAD_ButtonsHeld(0) : 0;
        u32 wd = wpad_ready ? WPAD_ButtonsDown(0) : 0;
        if ((wd & WPAD_BUTTON_HOME) || (pd & PAD_BUTTON_START))
            break;
        bool right = (wh & WPAD_BUTTON_RIGHT) || (ph & PAD_BUTTON_RIGHT) || PAD_StickX(0)>38;
        bool left  = (wh & WPAD_BUTTON_LEFT)  || (ph & PAD_BUTTON_LEFT)  || PAD_StickX(0)<-38;
        bool down  = (wh & WPAD_BUTTON_DOWN)  || (ph & PAD_BUTTON_DOWN)  || PAD_StickY(0)<-38;
        bool up    = (wh & WPAD_BUTTON_UP)    || (ph & PAD_BUTTON_UP)    || PAD_StickY(0)>38;
        u64 now = gettime();
        float delta = (float)ticks_to_microsecs(now-previous)*.000001f;
        previous = now;
        if (game.view != ROOM) {
            int next=(wd & (WPAD_BUTTON_RIGHT|WPAD_BUTTON_DOWN)) ||
                     (pd & (PAD_BUTTON_RIGHT|PAD_BUTTON_DOWN));
            int previous_item=(wd & (WPAD_BUTTON_LEFT|WPAD_BUTTON_UP)) ||
                              (pd & (PAD_BUTTON_LEFT|PAD_BUTTON_UP));
            game_select(&game,next-previous_item);
        }
        int previous_track=game.music_track;
        game_tick(&game,right-left,down-up,delta,(wd & WPAD_BUTTON_A) || (pd & PAD_BUTTON_A),
                  (wd & WPAD_BUTTON_B) || (pd & PAD_BUTTON_B));
        if (game.music_track!=previous_track && !play_music(game.music_track))
            game.music_track=0;
        render(&game,frame);
        present(wide);
    }
    if (wpad_ready)
        WPAD_Shutdown();
    ASND_End();
    VIDEO_SetBlack(true);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    return 0;
}
