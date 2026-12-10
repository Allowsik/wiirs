#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <stdlib.h>

#include "scene.h"
#include "music.h"

static Game game;
static uint16_t frame[WIDTH*HEIGHT];
static uint32_t rgb[WIDTH*HEIGHT];
static LARGE_INTEGER clock_frequency, last_tick;
static bool interact_pending,back_pending;
static int pulse_x,pulse_y;
static HWAVEOUT music_device;
static WAVEHDR music_header;
static int16_t *music_samples;

static void stop_music(void)
{
    if (!music_device)
        return;
    waveOutReset(music_device);
    if (music_header.dwFlags & WHDR_PREPARED)
        waveOutUnprepareHeader(music_device,&music_header,sizeof music_header);
    waveOutClose(music_device);
    music_device=NULL;
    free(music_samples);
    music_samples=NULL;
}

static bool play_music(int track)
{
    WAVEFORMATEX format={.wFormatTag=WAVE_FORMAT_PCM,.nChannels=1,.nSamplesPerSec=MUSIC_RATE,
                        .nAvgBytesPerSec=2*MUSIC_RATE,.nBlockAlign=2,.wBitsPerSample=16};
    if (waveOutOpen(&music_device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)
        return false;
    const MusicTrack *song=&music_tracks[track-1];
    unsigned samples=song->length;
    music_samples=malloc(samples*sizeof *music_samples);
    if (!music_samples) {
        stop_music();
        return false;
    }
    for (unsigned i=0;i<samples;i++)
        music_samples[i]=(int16_t)(song->samples[i]*256);
    music_header=(WAVEHDR){.lpData=(char *)music_samples,.dwBufferLength=samples*2,
                           .dwFlags=WHDR_BEGINLOOP|WHDR_ENDLOOP,.dwLoops=0xffffffffu};
    if (waveOutPrepareHeader(music_device,&music_header,sizeof music_header)==MMSYSERR_NOERROR &&
        waveOutWrite(music_device,&music_header,sizeof music_header)==MMSYSERR_NOERROR)
        return true;
    stop_music();
    return false;
}

static const BITMAPINFO display = {
    .bmiHeader = {
        .biSize = sizeof(BITMAPINFOHEADER),
        .biWidth = WIDTH,
        .biHeight = -HEIGHT,
        .biPlanes = 1,
        .biBitCount = 32,
        .biCompression = BI_RGB
    }
};

static bool key(int virtual_key)
{
    return (GetKeyState(virtual_key) & 0x8000) != 0;
}

static void tick(HWND window)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    float dt = (float)(now.QuadPart-last_tick.QuadPart)/(float)clock_frequency.QuadPart;
    last_tick=now;
    const bool active = GetForegroundWindow()==window;
    int x = active ? key(VK_RIGHT)-key(VK_LEFT) : 0;
    int y = active ? key(VK_DOWN)-key(VK_UP) : 0;
    if (active && !x && !y) {
        x=pulse_x;
        y=pulse_y;
    }
    pulse_x=0;
    pulse_y=0;
    int previous_track=game.music_track;
    game_tick(&game,x,y,dt,interact_pending,back_pending);
    if (game.music_track!=previous_track) {
        stop_music();
        if (game.music_track && !play_music(game.music_track))
            game.music_track=0;
    }
    if (game.ding || game.pop)
        PlaySoundA((const char *)(game.pop ? microwave_pop : microwave_sound),NULL,
                   SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
    interact_pending=false;
    back_pending=false;
    InvalidateRect(window,NULL,FALSE);
}

static void paint(HWND window)
{
    PAINTSTRUCT paint;
    HDC device = BeginPaint(window,&paint);
    RECT client;
    GetClientRect(window,&client);
    const int horizontal=client.right/16, vertical=client.bottom/9;
    const int scale=horizontal<vertical ? horizontal : vertical;
    const int width=scale*16, height=scale*9;
    FillRect(device,&client,GetStockObject(BLACK_BRUSH));
    if (scale>0) {
        render(&game,frame);
        for (int i=0; i<WIDTH*HEIGHT; i++) {
            unsigned px=frame[i];
            unsigned r=(px>>11)*255/31;
            unsigned g=((px>>5)&63)*255/63;
            unsigned b=(px&31)*255/31;
            rgb[i]=(r<<16)|(g<<8)|b;
        }
        SetStretchBltMode(device,COLORONCOLOR);
        StretchDIBits(device,(client.right-width)/2,(client.bottom-height)/2,
            width,height,0,0,WIDTH,HEIGHT,rgb,&display,DIB_RGB_COLORS,SRCCOPY);
    }
    EndPaint(window,&paint);
}

static LRESULT CALLBACK handle(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_TIMER:
        tick(window);
        return 0;
    case WM_PAINT:
        paint(window);
        return 0;
    case WM_KEYDOWN:
        if (wparam==VK_ESCAPE || wparam==VK_BACK || wparam=='B') {
            if (wparam==VK_ESCAPE && game.view==ROOM && !game.seat)
                DestroyWindow(window);
            else
                back_pending=true;
        } else if (!(lparam & (1L<<30))) {
            if (wparam=='A' || wparam=='Z' || wparam==VK_RETURN)
                interact_pending=true;
            int x=(wparam==VK_RIGHT)-(wparam==VK_LEFT);
            int y=(wparam==VK_DOWN)-(wparam==VK_UP);
            if (game.view!=ROOM)
                game_select(&game,x+y);
            else if (x || y) {
                pulse_x=x;
                pulse_y=y;
            }
        }
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *sizes=(MINMAXINFO *)lparam;
        sizes->ptMinTrackSize=(POINT){360,285};
        return 0;
    }
    case WM_DESTROY:
        stop_music();
        KillTimer(window,1);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window,message,wparam,lparam);
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show)
{
    (void)previous;
    (void)command;
    WNDCLASSW type={
        .lpfnWndProc=handle, .hInstance=instance, .lpszClassName=L"WrsMiniSimulator",
        .hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512))
    };
    if (!RegisterClassW(&type))
        return 1;
    const DWORD style=WS_OVERLAPPEDWINDOW;
    RECT size={0,0,WIDTH*2,HEIGHT*2};
    AdjustWindowRect(&size,style,FALSE);
    HWND window=CreateWindowW(type.lpszClassName,L"WiiRS MiNI | Windows",
        style,CW_USEDEFAULT,CW_USEDEFAULT,size.right-size.left,size.bottom-size.top,
        NULL,NULL,instance,NULL);
    if (!window)
        return 1;

    game_init(&game);
    QueryPerformanceFrequency(&clock_frequency);
    QueryPerformanceCounter(&last_tick);
    ShowWindow(window,show);
    SetTimer(window,1,16,NULL);
    MSG msg;
    BOOL result;
    while ((result=GetMessageW(&msg,NULL,0,0))>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return result<0 ? 1 : (int)msg.wParam;
}
