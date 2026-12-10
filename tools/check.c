#include "scene.h"
#include "gx_tiles.h"
#include "music.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { STEPS_PER_TILE=10, MAP_W=100, MAP_H=160, MAP_SIZE=MAP_W*MAP_H };
static int queue[MAP_SIZE];
static bool reached[MAP_SIZE];
static uint16_t frame[WIDTH*HEIGHT], prior[WIDTH*HEIGHT];

static void check_texture_band(void)
{
    uint16_t linear[GX_BAND_PIXELS], previous[GX_BAND_PIXELS], tiled[GX_BAND_PIXELS];
    for (unsigned i=0;i<GX_BAND_PIXELS;i++)
        linear[i]=(uint16_t)i;
    assert(gx_update_band(linear,previous,tiled,true));
    for (unsigned i=0;i<GX_BAND_PIXELS;i++) {
        unsigned tile=i/16, row=(i%16)/4, col=i%4;
        assert(tiled[i]==linear[row*WIDTH+tile*4+col]);
    }
    assert(!gx_update_band(linear,previous,tiled,false));
    linear[GX_BAND_PIXELS-1]=0xffff;
    assert(gx_update_band(linear,previous,tiled,false));
    assert(tiled[GX_BAND_PIXELS-1]==0xffff);
}

static void press(Game *g)
{
    game_tick(g,0,0,.2f,true,false);
    render(g,frame);
}

static void snapshot(const char *path)
{
    FILE *f = fopen(path,"wb");
    assert(f);
    fprintf(f,"P6\n%d %d\n255\n",WIDTH,HEIGHT);
    for (int i=0; i<WIDTH*HEIGHT; i++) {
        unsigned value = frame[i];
        fputc((value>>11)*255/31,f);
        fputc(((value>>5)&63)*255/63,f);
        fputc((value&31)*255/31,f);
    }
    assert(!fclose(f));
}

int main(void)
{
    check_texture_band();
    static const int dx[] = {-1,1,0,0}, dy[] = {0,0,-1,1};
    Game game;
    game_init(&game);
    assert(!blocked(game.x,game.y));
    render(&game,frame);
    snapshot("spawn.ppm");
    memcpy(prior,frame,sizeof(frame));
    game_tick(&game,0,0,.9f,false,false);
    render(&game,frame);
    assert(memcmp(frame,prior,sizeof(frame)));
    const float spawn_x=game.x, spawn_y=game.y;
    for (int i=0; i<30; i++)
        game_tick(&game,0,-1,1.f/60,false,false);
    assert(game.x > spawn_x && game.y < spawn_y);
    render(&game,frame);
    assert(memcmp(frame,prior,sizeof(frame)));

    game_init(&game);
    queue[0]=(int)(game.y*STEPS_PER_TILE)*MAP_W + (int)(game.x*STEPS_PER_TILE);
    reached[queue[0]]=true;
    unsigned tested=0;
    uint64_t props_tested=0;
    float microwave_x=0,microwave_y=0,laptop_x=0,laptop_y=0;
    float vape_x=0,vape_y=0;
    unsigned laptop_targets=0, laptop_seats=0;
    static const char *snapshots[VIEW_COUNT]={NULL,"fridge.ppm","tv.ppm","oven.ppm",
        "board.ppm","cork.ppm","tree.ppm","cans.ppm","games.ppm","speaker.ppm"};
    for (int read=0, write=1; read<write; read++) {
        int x=queue[read]%MAP_W, y=queue[read]/MAP_W;
        float u=x/(float)STEPS_PER_TILE, v=y/(float)STEPS_PER_TILE;
        const Prop *target=prop_at(u,v);
        enum Action action=target ? target->action : NONE;
        const uint64_t prop_bit=target ? UINT64_C(1)<<(target-props) : 0;
        if (action && !(props_tested & prop_bit)) {
            game_init(&game);
            game_tick(&game,0,0,.2f,false,true);
            game.x=u;
            game.y=v;
            render(&game,prior);
            if (action==BOARD) {
                game_tick(&game,0,0,.2f,false,false);
                render(&game,frame);
                snapshot("board_outline.ppm");
            }
            press(&game);
            assert(game.notice==action);
            assert(memcmp(frame,prior,sizeof(frame)));
            if (action==SOFA || action==CHAIR) {
                assert(game.seat==target);
                const Prop *slot=seat_laptop(target);
                game_tick(&game,0,0,.2f,false,false);
                if (slot) {
                    press(&game);
                    assert(game.seat==target && game.held==NOTEBOOK);
                    assert(!(game.laptop_slots & (1u<<slot->seat_direction)));
                    press(&game);
                    assert(game.seat==target && game.held==EMPTY && game.laptop_slots==3);
                    laptop_seats |= 1u<<slot->seat_direction;
                    game_tick(&game,0,0,.2f,false,true);
                } else if (game.nearby==VAPE) {
                    press(&game);
                    assert(game.seat==target && game.held==XLIM);
                    press(&game);
                    assert(game.seat==target && game.held==EMPTY);
                    game_tick(&game,0,0,.2f,false,true);
                } else {
                    press(&game);
                    assert(game.seat==target && game.held==EMPTY);
                    game_tick(&game,0,0,.2f,false,true);
                }
                assert(!game.seat && !blocked(game.x,game.y));
                press(&game);
                assert(game.seat==target);
                game_tick(&game,1,0,1.f/60,false,false);
                assert(!game.seat && !blocked(game.x,game.y));
            }
            if (action==LAPTOP) {
                laptop_x=u;
                laptop_y=v;
                assert(game.held==NOTEBOOK);
                assert(!(game.laptop_slots & (1u<<target->seat_direction)));
                press(&game);
                assert(game.held==EMPTY && game.laptop_slots==3);
                laptop_targets++;
            }
            if (action==VAPE) {
                vape_x=u;
                vape_y=v;
                assert(game.held==XLIM);
                game_tick(&game,0,0,.1f,false,false);
                assert(game.puffs[PUFF_COUNT-1].active);
                game_tick(&game,0,0,1.7f,false,false);
                assert(game.puffs[PUFF_COUNT-2].active);
                render(&game,frame);
                snapshot("vape_cloud.ppm");
                press(&game);
                assert(game.held==EMPTY);
                game_tick(&game,0,0,PUFF_SECONDS,false,false);
                for (int i=0;i<PUFF_COUNT;i++)
                    assert(!game.puffs[i].active);
            }
            if (action==DAB) {
                assert(game.dab_message && !game.smoke_time);
                snapshot("dab_message.ppm");
                game_tick(&game,0,0,1,false,false);
                assert(game.dab_message && !game.smoke_time);
                press(&game);
                assert(!game.dab_message && game.smoke_time==SMOKE_SECONDS);
                game_tick(&game,0,0,1,false,false);
                render(&game,prior);
                game_tick(&game,1,1,2.4f,true,false);
                assert(game.x==u && game.y==v && !game.game_over);
                render(&game,frame);
                assert(memcmp(frame,prior,sizeof(frame)));
                snapshot("dab_smoke.ppm");
                game_tick(&game,0,0,2,false,false);
                assert(game.game_over);
                press(&game);
                assert(!game.game_over && !game.dab_message && !game.smoke_time &&
                       game.held==JACKET && !game.jacket_on_floor);
                game_tick(&game,0,0,.2f,false,true);
                game.x=u;
                game.y=v;
                press(&game);
                assert(game.dab_message);
            }
            if (game.view!=ROOM) {
                snapshot(snapshots[game.view]);
                if (game.view==VIEW_SPEAKER) {
                    game_select(&game,-1);
                    assert(game.selected==MUSIC_TRACKS-1);
                    press(&game);
                    assert(game.music_track==MUSIC_TRACKS);
                    press(&game);
                    assert(game.music_track==0);
                    press(&game);
                    game_tick(&game,0,0,.2f,false,true);
                    assert(game.view==ROOM && game.music_track==MUSIC_TRACKS);
                    press(&game);
                    assert(game.view==VIEW_SPEAKER && game.selected==MUSIC_TRACKS-1);
                }
                if (game.view==VIEW_GAMES) {
                    game_select(&game,-1);
                    assert(game.selected==4);
                    press(&game);
                    assert(game.notice_time>0);
                } else if (game.view==VIEW_FRIDGE) {
                    for (int i=0;i<3;i++) {
                        assert(game.selected==i);
                        press(&game);
                        assert(game.held==(enum Item)(PIEROGI+i));
                        press(&game);
                        assert(game.held==EMPTY && game.fridge_slots==7);
                        game_select(&game,1);
                    }
                    press(&game);
                    assert(game.held==PIEROGI && !(game.fridge_slots&1u));
                    game_select(&game,1);
                    press(&game);
                    assert(game.held==PIEROGI && game.fridge_slots==6);
                } else if (game.view==VIEW_MICROWAVE) {
                    microwave_x=u;
                    microwave_y=v;
                }
                game_tick(&game,0,0,.2f,false,true);
                assert(game.view==ROOM);
            }
            props_tested|=prop_bit;
            tested|=1u<<action;
            printf("Action %d reached and rendered at %.2f,%.2f\n",action,u,v);
        }
        for (int i=0; i<4; i++) {
            int nx=x+dx[i], ny=y+dy[i], next=ny*MAP_W+nx;
            if (nx<0 || nx>=MAP_W || ny<0 || ny>=MAP_H || reached[next])
                continue;
            if (!blocked(nx/(float)STEPS_PER_TILE,ny/(float)STEPS_PER_TILE)) {
                reached[next]=true;
                queue[write++]=next;
            }
        }
    }
    if (tested!=((1u<<ACTION_COUNT)-2))
        fprintf(stderr,"Unreachable actions mask: 0x%x\n",tested^((1u<<ACTION_COUNT)-2));
    assert(tested==((1u<<ACTION_COUNT)-2));
    assert(laptop_targets==2);
    assert(laptop_seats==3);
    game_init(&game);
    game.x=vape_x;
    game.y=vape_y;
    game.held=NOTEBOOK;
    press(&game);
    assert(game.held==NOTEBOOK && game.notice_time>0);
    for (int i=0; i<prop_count; i++) {
        if (props[i].solid)
            assert(blocked(props[i].x+props[i].w/2,props[i].y+props[i].d/2));
        if (props[i].action==CHAIR)
            assert(props_tested & (UINT64_C(1)<<i));
    }
    game_init(&game);
    game.x=microwave_x;
    game.y=microwave_y;
    game.held=PIEROGI;
    press(&game);
    assert(game.view==VIEW_MICROWAVE);
    press(&game);
    assert(game.held==EMPTY && game.oven==OVEN_SETUP);
    game_tick(&game,0,0,1.7f,false,false);
    assert(game.view==ROOM && game.oven==OVEN_COOKING && game.oven_time==30);
    game_tick(&game,0,0,29.9f,false,false);
    assert(game.oven==OVEN_COOKING && !game.ding);
    game_tick(&game,0,0,.2f,false,false);
    assert(game.oven==OVEN_READY && game.ding);
    render(&game,frame);
    snapshot("oven_ready.ppm");
    press(&game);
    assert(game.view==VIEW_MICROWAVE && !game.ding);
    press(&game);
    assert(game.oven==OVEN_EMPTY && game.view==ROOM && game.held==EMPTY);
    game_init(&game);
    game.x=laptop_x;
    game.y=laptop_y;
    press(&game);
    assert(game.held==JACKET && game.laptop_slots==3);
    game_tick(&game,0,0,.2f,false,true);
    assert(game.held==EMPTY && game.jacket_on_floor && jacket_in_reach(&game));
    assert(game.jacket_x==laptop_x && game.jacket_y==laptop_y);
    game.x=spawn_x;
    game.y=spawn_y;
    game_tick(&game,0,0,.2f,false,true);
    assert(game.held==EMPTY && !jacket_in_reach(&game));
    game.x=laptop_x;
    game.y=laptop_y;
    game_tick(&game,0,0,.2f,false,true);
    assert(game.held==JACKET && !game.jacket_on_floor);
    game_tick(&game,0,0,.2f,false,true);
    press(&game);
    const unsigned remaining_laptops=game.laptop_slots;
    assert(game.held==NOTEBOOK && remaining_laptops!=3);
    game_tick(&game,0,0,.2f,false,true);
    assert(game.held==NOTEBOOK && game.jacket_on_floor);
    game.x=microwave_x;
    game.y=microwave_y;
    press(&game);
    assert(game.view==VIEW_MICROWAVE);
    press(&game);
    assert(game.oven_item==NOTEBOOK && game.held==EMPTY && game.oven==OVEN_SETUP);
    game_tick(&game,0,0,1.7f,false,false);
    assert(game.view==ROOM && game.oven_time==10 && !game.pop);
    press(&game);
    assert(game.view==VIEW_MICROWAVE);
    game_tick(&game,0,0,9.79f,false,false);
    assert(game.oven==OVEN_COOKING && !game.pop && !game.ding);
    game_tick(&game,0,0,.02f,false,false);
    assert(game.pop && !game.ding && game.oven==OVEN_EMPTY && game.oven_item==EMPTY);
    assert(game.held==EMPTY && game.laptop_slots==remaining_laptops &&
           game.view==ROOM && game.fire_time==FIRE_SECONDS);
    render(&game,frame);
    snapshot("laptop_blast_room.ppm");
    memcpy(prior,frame,sizeof(frame));
    game_tick(&game,1,0,1.8f,true,true);
    assert(!game.pop && game.view==ROOM && game.fire_time>0 && !game.game_over);
    assert(game.x==microwave_x && game.y==microwave_y);
    render(&game,frame);
    assert(memcmp(frame,prior,sizeof(frame)));
    snapshot("room_fire.ppm");
    game_tick(&game,0,0,2,false,false);
    assert(game.fire_time==0 && game.game_over && !game.pop);
    render(&game,frame);
    snapshot("game_over.ppm");
    press(&game);
    assert(!game.game_over && game.view==ROOM && game.held==JACKET && !game.jacket_on_floor && game.laptop_slots==3 &&
           game.fridge_slots==7 && game.oven==OVEN_EMPTY && !game.seat && !game.switches &&
           game.x==spawn_x && game.y==spawn_y);
    game_init(&game);
    game.x=1.36f;
    game.y=5.2f;
    assert(!blocked(game.x,game.y));
    render(&game,frame);
    snapshot("shelf_fade.ppm");
    assert(!memcmp(microwave_sound,"RIFF",4) && !memcmp(microwave_sound+8,"WAVE",4));
    assert(!memcmp(microwave_pop,"RIFF",4) && !memcmp(microwave_pop+8,"WAVE",4));
    puts("Host checks passed");
    return 0;
}
