#include "scene.h"
#include "music.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t world[WIDTH*HEIGHT];
static int16_t depth[WIDTH*HEIGHT];
static uint8_t owner[WIDTH*HEIGHT];
static unsigned rendered_switches = ~0u;
static unsigned rendered_laptops = ~0u;
static bool rendered_fade;
static bool rendered_vape, rendered_dab;

static const char *names[ACTION_COUNT] = {
    "", "KANAPA", "TELEWIZOR", "KOMPUTER", "LODOWKA", "TABLICA", "PLANSZOWKI", "KRZESLO",
    "TABLICA KORKOWA", "CHOINKA", "WOREK Z PUSZKAMI", "MIKROFALOWKA", "LAPTOP",
    "DROBIAZG PRZY CHOINCE", "OXVA XLIM PRO 2 DNA", "JBL PARTYBOX"
};
static const char *verbs[ACTION_COUNT] = {
    "", "USIADZ", "OBEJRZYJ", "URUCHOM", "OTWORZ", "PRZECZYTAJ", "WYBIERZ GRE", "USIADZ",
    "OBEJRZYJ", "OBEJRZYJ", "ZAJRZYJ", "OTWORZ", "PODNIES", "PODNIES", "PODNIES", "WYBIERZ MUZYKE"
};
static const char *items[]={"PUSTE","PIEROGI Z ZABKI","MONSTER","MARYJKA","LAPTOP","XLIM PRO 2 DNA","KURTKA"};
static const char *board_games[]={"CATAN","DIXIT","TAJNIACY","CARCASSONNE","DOBBLE"};
static const uint16_t light=0xf6b0, muted=0xbdf7, gold=0xef13, teal=0x6db1, panel=0x10a4;

// Each hexadecimal row contains a 5-pixel-wide character.
static const uint8_t alphabet[26][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4}, {17,17,17,21,21,27,17}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31}
};
static const uint8_t digits[10][7]={
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};

static void rect(uint16_t *out, int x, int y, int w, int h, uint16_t color)
{
    for (int j = y; j < y+h; j++)
        for (int i = x; i < x+w; i++)
            out[j*WIDTH+i] = color;
}

static void label(uint16_t *out, int x, int y, const char *s, uint16_t color, int scale)
{
    static const uint8_t small_i[]={0,4,0,12,4,4,14};
    for (; *s; s++, x+=6*scale) {
        const uint8_t *rows=*s>='A' && *s<='Z' ? alphabet[*s-'A'] :
                            *s>='0' && *s<='9' ? digits[*s-'0'] : *s=='i' ? small_i : NULL;
        if (!rows) {
            if (*s==':') {
                rect(out,x+2*scale,y+2*scale,scale,scale,color);
                rect(out,x+2*scale,y+5*scale,scale,scale,color);
            }
            continue;
        }
        for (int j = 0; j < 7; j++)
            for (int i = 0; i < 5; i++)
                if (rows[j] & (16 >> i))
                    rect(out,x+i*scale,y+j*scale,scale,scale,color);
    }
}

static uint16_t blend(uint16_t a,uint16_t b)
{
    return (uint16_t)(((a & 0xf7de)>>1)+((b & 0xf7de)>>1));
}

static void compose(const Game *game,bool fade,bool vape_held,bool dab_taken)
{
    memcpy(world,room_pixels,sizeof(world));
    for (int i = 0; i < WIDTH*HEIGHT; i++)
        depth[i] = -1;
    memset(owner,0,sizeof(owner));
    // The grey shelf is drawn last so floor and objects remain visible through it.
    for (int pass=0; pass<2; pass++) for (int n = 0; n < prop_count; n++) {
        const Prop *p = &props[n];
        if ((p->action==GAMES) != (pass==1))
            continue;
        bool alternate = (game->switches & (1u << p->action)) != 0;
        if (alternate != p->alternate)
            continue;
        if (p->action==LAPTOP && !(game->laptop_slots & (1u<<p->seat_direction)))
            continue;
        if ((p->action==VAPE && vape_held) || (p->action==DAB && dab_taken))
            continue;
        for (int i = 0; i < p->width; i++) {
            // In camera coordinates (y, 10-x), a column has constant u-v.
            float q = (p->sx+i-ORIGIN_X)/(float)TILE_WIDTH;
            float front_v = fminf(10-p->x,p->y+p->d-q);
            const int16_t layer = (int16_t)lroundf(100*(2*front_v+q));
            for (int j = 0; j < p->height; j++) {
                uint16_t color = p->pixels[j*p->width+i];
                int dst = (p->sy+j)*WIDTH+p->sx+i;
                bool tabletop=(p->action==LAPTOP || p->action==VAPE) && owner[dst]==table_index+1;
                bool tree_table=p->action==DAB && owner[dst] && props[owner[dst]-1].action==TREE;
                bool countertop=p->action==MICROWAVE && owner[dst]==microwave_index;
                if (color && (layer >= depth[dst] || tabletop || tree_table || countertop)) {
                    world[dst] = p->action==GAMES && fade ? blend(world[dst],color) : color;
                    if (layer>depth[dst])
                        depth[dst]=layer;
                    owner[dst] = (uint8_t)(n+1);
                }
            }
        }
    }
    rendered_switches = game->switches;
    rendered_laptops = game->laptop_slots;
    rendered_fade = fade;
    rendered_vape = vape_held;
    rendered_dab = dab_taken;
}

static void draw_interaction_outline(const Game *game,uint16_t *out)
{
    const Prop *p=game_target(game);
    if (!p || p==game->seat)
        return;
    if ((game->switches & (1u<<p->action)) && p+1<props+prop_count &&
        p[1].alternate && p[1].action==p->action)
        p++;

    const unsigned id=(unsigned)(p-props)+1;
    const int dx[]={-1,1,0,0}, dy[]={0,0,-1,1};
    for (int y=0;y<p->height;y++) {
        for (int x=0;x<p->width;x++) {
            int k=(p->sy+y)*WIDTH+p->sx+x;
            if (owner[k]!=id)
                continue;
            for (int i=0;i<4;i++) {
                int ox=x+dx[i], oy=y+dy[i];
                int sx=p->sx+ox, sy=p->sy+oy;
                if (sx<0 || sx>=WIDTH || sy<0 || sy>=HEIGHT)
                    continue;
                if (ox>=0 && ox<p->width && oy>=0 && oy<p->height &&
                    p->pixels[oy*p->width+ox])
                    continue;
                int edge=sy*WIDTH+sx;
                if (depth[edge]<=depth[k])
                    out[edge]=blend(world[edge],0xffff);
            }
        }
    }
}

static void draw_floor_jacket(const Game *game,uint16_t *out)
{
    static const char pixels[][22]={
        "       1111          ",
        "     11333211        ",
        "    12312222211      ",
        "  11323122233321     ",
        " 12332112232322211   ",
        "123221 112222222321  ",
        "12211   123222123321 ",
        " 11      122211122221",
        "          111   1111 "
    };
    static const uint16_t palette[]={0,0x2969,0x520f,0x72f4};
    float camera_depth=10-game->jacket_x+game->jacket_y;
    int sx=(int)lroundf(ORIGIN_X+TILE_WIDTH*(game->jacket_x+game->jacket_y-10))-10;
    int sy=(int)lroundf(ORIGIN_Y+(TILE_WIDTH*.5f)*camera_depth)-5;
    int layer=(int)lroundf(100*camera_depth);
    for (int y=0;y<(int)(sizeof pixels/sizeof pixels[0]);y++) {
        for (int x=0;pixels[y][x];x++) {
            int px=sx+x, py=sy+y;
            if (pixels[y][x]==' ' || px<0 || px>=WIDTH || py<0 || py>=HEIGHT)
                continue;
            int k=py*WIDTH+px;
            if (depth[k]<=layer)
                out[k]=palette[pixels[y][x]-'0'];
        }
    }
}

static void draw_player(const Game *game, uint16_t *out)
{
    const Prop *seat=game->seat;
    float x_world=seat ? seat->contact_x : game->x;
    float y_world=seat ? seat->contact_y : game->y;
    float camera_depth=10-x_world+y_world;
    int px = (int)lroundf(ORIGIN_X+TILE_WIDTH*(x_world+y_world-10));
    int py = (int)lroundf(ORIGIN_Y+(TILE_WIDTH*.5f)*camera_depth);
    int layer = (int)lroundf(100*camera_depth);
    const uint16_t *sprite = seat ? seated_pixels[seat->seat_direction] :
                                    avatar_pixels[game->direction][game->frame];
    if (seat)
        py -= 1;
    const int seat_id = seat ? (int)(seat-props)+1 : 0;
    const bool breathe=!game->stride && !seat && fmodf(game->clock,1.8f)<.8f;

    enum { PLAYER_WIDTH=18, PLAYER_HEIGHT=30, SEATED_HEIGHT=24 };
    for (int j = 0; j < (seat ? SEATED_HEIGHT : PLAYER_HEIGHT); j++) {
        for (int i = 0; i < PLAYER_WIDTH; i++) {
            int x = px+i-PLAYER_WIDTH/2;
            int y = py+j-(PLAYER_HEIGHT-2)-(breathe && j<PLAYER_HEIGHT/2);
            if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT)
                continue;
            int k = y*WIDTH+x;
            uint16_t color=sprite[(j*23/PLAYER_HEIGHT)*14+i*14/PLAYER_WIDTH];
            if (!color)
                continue;
            if (game->held==JACKET) {
                switch (color) {
                case 0x3c2e: color=0x520f; break;
                case 0x21e9: color=0x2969; break;
                case 0x6d93: color=0x8416; break;
                case 0x32ad: color=0x41ac; break;
                case 0x5531: color=0x72f4; break;
                default: break;
                }
            }
            if (depth[k] <= layer || (seat_id && owner[k] == seat_id))
                out[k] = color;
            else if (rendered_fade && owner[k] && props[owner[k]-1].action==GAMES)
                out[k]=blend(out[k],color);
        }
    }
}

static const char *notice(const Game *game)
{
    bool on = (game->switches & (1u << game->notice)) != 0;
    switch (game->notice) {
    case COMPUTER: return on ? "KOMPUTER GOTOWY" : "KOMPUTER USPIONY";
    case MICROWAVE: return "PIEROGI WYJETE";
    case LAPTOP: return game->held==EMPTY ? "TU NIE MA LAPTOPA" :
                        game->held==NOTEBOOK ? "TU JUZ STOI LAPTOP" : "MASZ PELNE RECE";
    case DAB:
    case VAPE: return "MASZ PELNE RECE";
    default: return "";
    }
}

static void draw_inventory(const Game *game,uint16_t *out)
{
    const char *item=game->held==EMPTY ? "PUSTO" : items[game->held];
    const int width=56+(int)strlen(item)*6;
    rect(out,14,12,width,15,0x1085);
    rect(out,12,10,width,15,0xdedc);
    rect(out,12,10,width,1,0x8dbd);
    label(out,18,14,"W RECE",0x428e,1);
    rect(out,59,13,1,9,0x9cfa);
    label(out,63,14,item,game->held==EMPTY ? 0x52ce : 0x21a8,1);
}

static void draw_hud(const Game *game, uint16_t *out)
{
    const int title_x=WIDTH-TITLE_WIDTH-12;
    for (int y=0;y<TITLE_HEIGHT;y++)
        for (int x=0;x<TITLE_WIDTH;x++) {
            uint16_t color=title_pixels[y*TITLE_WIDTH+x];
            if (color)
                out[(10+y)*WIDTH+title_x+x]=color;
        }
    label(out,title_x+17,50,"WIRTUALNE BIURO",0xbe1b,1);
    draw_inventory(game,out);

    const int hud_y=HEIGHT-18;
    rect(out,12,hud_y,WIDTH-24,16,0x10a4);
    rect(out,12,hud_y,WIDTH-24,1,0x52ae);
    if (game->seat && (game->nearby==CHAIR || game->nearby==SOFA)) {
        label(out,21,hud_y+5,"BRAK PRZEDMIOTU W ZASIEGU",muted,1);
        label(out,WIDTH-68,hud_y+5,"B  WSTAN",light,1);
    } else if (game->nearby != NONE) {
        rect(out,20,hud_y+3,11,11,teal);
        label(out,23,hud_y+5,"A",0x10a4,1);
        label(out,37,hud_y+5,names[game->nearby],light,1);
        const char *v=verbs[game->nearby];
        if (game->nearby==LAPTOP) {
            if (game->held==NOTEBOOK)
                v="ODLOZ";
            if (game->seat)
                label(out,WIDTH/2-24,hud_y+5,"B  WSTAN",muted,1);
        }
        if (game->nearby==VAPE) {
            if (game->held==XLIM)
                v="ODLOZ";
            if (game->seat)
                label(out,WIDTH/2-24,hud_y+5,"B  WSTAN",muted,1);
        }
        if (game->nearby==MICROWAVE && game->oven==OVEN_READY)
            v="ODBIERZ";
        label(out,WIDTH-20-(int)strlen(v)*6,hud_y+5,v,gold,1);
    } else {
        label(out,21,hud_y+5,"STRZALKI  RUCH",muted,1);
        label(out,WIDTH-98,hud_y+5,"A  INTERAKCJA",light,1);
    }
    if (!game->seat && game->held==JACKET)
        label(out,185,hud_y+5,"B  ODLOZ KURTKE",light,1);
    else if (!game->seat && game->held==EMPTY && jacket_in_reach(game))
        label(out,185,hud_y+5,"B  PODNIES KURTKE",light,1);
    if (game->notice_time > 0 && game->notice != NONE) {
        const char *s = notice(game);
        int w = (int)strlen(s)*6+14;
        rect(out,12,46,w,18,0x10a4);
        rect(out,12,46,2,18,gold);
        label(out,20,52,s,light,1);
    }
}

static void fridge_item(uint16_t *out,int x,enum Item item)
{
    if (item==PIEROGI) {
        rect(out,x+7,107,58,33,0x43ac);
        rect(out,x+9,109,54,26,0xef19);
        rect(out,x+9,109,54,9,0x3c8b);
        label(out,x+15,110,"ZABKA",0xffde,1);
        rect(out,x+12,135,47,2,0xd66f);
        for (int i=0;i<4;i++) {
            rect(out,x+15+i*11,124,8,6,0xe5ac);
            rect(out,x+16+i*11,123,6,2,0xff38);
        }
    } else if (item==MONSTER) {
        rect(out,x+25,88,23,52,0x18e4);
        rect(out,x+27,87,19,3,0xbdf7);
        rect(out,x+32,88,7,1,0x526a);
        rect(out,x+27,93,2,38,0x42a9);
        for (int i=0;i<3;i++)
            rect(out,x+30+i*5,105+i,3,14,0x95c6);
        rect(out,x+26,137,21,2,0x73ae);
    } else {
        rect(out,x+30,91,12,13,0x34ce);
        rect(out,x+32,94,2,9,0x9752);
        rect(out,x+31,88,10,5,0xbdf7);
        rect(out,x+24,104,24,36,0x5530);
        rect(out,x+26,112,20,20,0xff19);
        rect(out,x+28,121,16,5,0x9a48);
    }
}

static void oven_view(const Game *game,uint16_t *out)
{
    const bool setup=game->oven==OVEN_SETUP;
    int cover=game->oven==OVEN_COOKING ? 242 : 0;
    if (setup)
        cover=(int)(242*fminf(1,game->view_time/.56f));
    rect(out,67,75,252,103,0x2948);
    rect(out,72,80,242,93,0x6b28);
    for (int row=0;row<4;row++)
        for (int col=0;col<10;col++)
            rect(out,83+col*4,89+row*3,2,1,0x4927);
    for (int j=0;j<15;j++) {
        int half=(int)(88*sqrtf(fmaxf(0,1-(j-7)*(j-7)/49.f)));
        rect(out,192-half,141+j,2*half+1,1,j<9 ? 0xb48e : 0x932a);
    }
    rect(out,91,148,200,11,0x944a);
    rect(out,94,149,193,2,0xcca9);
    if (game->oven==OVEN_READY || setup) {
        if (game->oven_item==NOTEBOOK) {
            rect(out,162,100,55,33,0x2149);
            rect(out,165,103,49,26,0x4595);
            rect(out,168,108,24,2,0x8e38);
            rect(out,168,114,17,2,0x8e38);
            rect(out,154,133,71,7,0x7bcf);
            rect(out,182,135,15,2,0xbdf7);
        } else {
            fridge_item(out,157,PIEROGI);
        }
    }
    if (cover) {
        rect(out,72,80,cover,93,0x1acb);
        for (int y=84;y<170;y+=3)
            for (int x=76;x<72+cover-2;x+=4)
                rect(out,x,y,1,1,0x32cd);
        rect(out,72+cover-(cover<9 ? cover : 9),91,cover<7 ? cover : 7,67,0x8411);
    }
    char timer[9]="00:00";
    if (game->oven==OVEN_COOKING)
        snprintf(timer,sizeof(timer),"00:%02u",(unsigned)ceilf(game->oven_time)%100);
    else if (setup && game->view_time>.85f)
        snprintf(timer,sizeof(timer),"00:%02d",oven_duration(game->oven_item));
    else if (game->oven==OVEN_READY)
        memcpy(timer,"GOTOWE",7);
    label(out,337,89,timer,0x96ed,1);
    if (setup && game->view_time>.85f)
        rect(out,340,161,35,12,0xaecf);
}

static void draw_blast(uint16_t *out,int x,int y,float time,int scale)
{
    const float age=1.35f-time;
    for (int i=0;i<20;i++) {
        const float angle=i*.3141593f;
        const float radius=(6+i%4*3)+(18+i%5*7)*age;
        const int px=x+(int)(cosf(angle)*radius*scale);
        const int py=y+(int)((sinf(angle)*radius*.56f-13*age)*scale);
        const int size=scale*(age<.45f ? 3 : 2);
        if (px<0 || py<0 || px+size>WIDTH || py+size>HEIGHT)
            continue;
        uint16_t color=age<.42f ? (i%2 ? 0xfda7 : 0xff76) :
                       age<.87f ? (i%2 ? 0xc36a : 0xf4ca) : 0x62cb;
        rect(out,px,py,size,size,color);
    }
    if (age<.30f) {
        int r=scale*(6+(int)(age*24));
        rect(out,x-r,y-r/2,2*r,r,0xf4a4);
        rect(out,x-r/2,y-r, r,2*r,0xfde5);
        rect(out,x-r/2,y-r/3,r,2*r/3,0xffd5);
    }
}

static void draw_fire(const Game *game,uint16_t *out)
{
    const Prop *oven=&props[microwave_index];
    const float u=oven->contact_x,v=oven->contact_y;
    const float age=FIRE_SECONDS-game->fire_time;
    const int oven_x=(int)lroundf(ORIGIN_X+TILE_WIDTH*(u+v-10));
    const int oven_y=oven->sy+8;
    const float spread=1.5f+6.6f*age;

    for (int gy=0;gy<16;gy++) {
        for (int gx=0;gx<10;gx++) {
            const unsigned seed=(unsigned)(gx*131+gy*157+gx*gy*41);
            float x=gx+.24f+(seed%7)*.09f, y=gy+.24f+((seed>>3)%7)*.09f;
            float distance=hypotf(x-u,y-v);
            if (distance>spread || (seed%5==1 && distance>1.8f))
                continue;
            float growth=fminf(1,(spread-distance)*.46f+.2f);
            int sx=(int)lroundf(ORIGIN_X+TILE_WIDTH*(x+y-10));
            int sy=(int)lroundf(ORIGIN_Y+TILE_WIDTH*.5f*(10-x+y));
            for (int col=-4;col<=4;col++) {
                float flicker=.76f+.24f*sinf(game->clock*19+seed*.13f+col*.87f);
                int height=1+(int)((16-abs(col)*3)*growth*flicker);
                rect(out,sx+col,sy-height,1,height+1,0xda64);
                if (height>4)
                    rect(out,sx+col,sy-height*2/3,1,height*2/3,0xfca6);
                if (height>8)
                    rect(out,sx+col,sy-height/3,1,height/3,0xff38);
            }
            if (growth>.65f) {
                int ember=(int)fmodf(game->clock*17+seed*.16f,15);
                rect(out,sx+(int)(seed%7)-3,sy-12-ember,1,2,0xfdec);
            }
        }
    }
    if (age<1.35f)
        draw_blast(out,oven_x,oven_y,1.35f-age,2);
    if (age<.13f || game->fire_time<.5f) {
        uint16_t tone=age<.13f ? 0xf586 : 0x2006;
        for (int i=0;i<WIDTH*HEIGHT;i++)
            out[i]=blend(out[i],tone);
    }
    rect(out,12,17,132,18,panel);
    rect(out,12,17,2,18,0xf4a4);
    label(out,20,23,age<.8f ? "LAPTOP EKSPLODOWAL" : "OGIEN SIE ROZCHODZI",gold,1);
}

static void draw_ending(const Game *game,uint16_t *out)
{
    rect(out,0,0,WIDTH,HEIGHT,0x1867);
    for (int i=0;i<74;i++) {
        int x=(29+i*73)%WIDTH;
        int y=(251+i*41-(int)(game->clock*18))%HEIGHT;
        if (y<0)
            y+=HEIGHT;
        rect(out,x,y,1,1,i%4==0 ? 0xf4a4 : 0x79a9);
    }
    rect(out,66,67,316,117,0x2108);
    rect(out,66,67,316,2,0xf4a4);
    rect(out,66,182,316,2,0x6a68);
    label(out,106,91,"KONIEC WRS",gold,4);
    rect(out,128,141,192,25,panel);
    label(out,158,150,"A  RESTART POZIOMU",light,1);
}

static uint16_t smoke_tint(uint16_t under,uint16_t smoke,unsigned opacity)
{
    unsigned inverse=16-opacity;
    unsigned outer=((under&0xf81f)*inverse+(smoke&0xf81f)*opacity)>>4;
    unsigned green=((under&0x07e0)*inverse+(smoke&0x07e0)*opacity)>>4;
    return (uint16_t)((outer&0xf81f)|(green&0x07e0));
}

static void smoke_cloud(uint16_t *out,int x,int y,int rx,int ry,unsigned opacity)
{
    static const int lobes[][3]={{-6,1,7},{-2,-3,9},{4,-2,8},{8,2,6},{0,3,10}};
    for (unsigned i=0;i<sizeof(lobes)/sizeof(*lobes);i++) {
        int cx=x+lobes[i][0]*rx/10, cy=y+lobes[i][1]*ry/6;
        int a=1+rx*lobes[i][2]/15, b=1+ry*lobes[i][2]/13;
        const int a2=a*a,b2=b*b;
        const int first_row=cy-b<0 ? 0 : cy-b;
        const int last_row=cy+b>=HEIGHT ? HEIGHT-1 : cy+b;
        const uint16_t color=i%2 ? 0xdf39 : 0xbeb9;
        int extent=a;
        for (int py=first_row;py<=last_row;py++) {
            const int dy=py-cy, limit=a2*(b2-dy*dy);
            while (extent*extent*b2>limit)
                extent--;
            while (extent<a && (extent+1)*(extent+1)*b2<=limit)
                extent++;
            const int left=cx-extent<0 ? 0 : cx-extent;
            const int right=cx+extent>=WIDTH ? WIDTH-1 : cx+extent;
            uint16_t *row=out+py*WIDTH;
            for (int px=left;px<=right;px++)
                row[px]=smoke_tint(row[px],color,opacity);
        }
    }
}

static void draw_puffs(const Game *game,uint16_t *out)
{
    static const int drift[]={1,1,-1,-1};
    for (int i=0;i<PUFF_COUNT;i++) {
        const Puff *p=&game->puffs[i];
        if (!p->active)
            continue;
        float life=p->age/PUFF_SECONDS;
        int x=(int)lroundf(ORIGIN_X+TILE_WIDTH*(p->x+p->y-10)+drift[p->direction]*(4+24*life));
        int y=(int)lroundf(ORIGIN_Y+TILE_WIDTH*.5f*(10-p->x+p->y)-18-16*life);
        smoke_cloud(out,x,y,4+(int)(11*life),3+(int)(6*life),(unsigned)ceilf(8*(1-life)));
    }
}

static void draw_dab_smoke(const Game *game,uint16_t *out)
{
    const Prop *dab=&props[dab_index];
    float age=SMOKE_SECONDS-game->smoke_time;
    unsigned haze=(unsigned)(15*age/SMOKE_SECONDS);
    for (int k=0;k<WIDTH*HEIGHT;k++)
        out[k]=smoke_tint(out[k],0xc6d8,haze);
    for (int i=0;i<11;i++) {
        float life=age-i*.26f;
        if (life<0)
            continue;
        int x=dab->sx+(int)(life*(8+(i%5)*15)+sinf(i+life*3)*life*9);
        int y=dab->sy-(int)(life*(10+i%4*10));
        smoke_cloud(out,x,y,6+(int)(life*15),4+(int)(life*8),6);
    }
}

static void draw_dab_message(uint16_t *out)
{
    for (int k=0;k<WIDTH*HEIGHT;k++)
        out[k]=blend(out[k],panel);
    rect(out,50,73,348,106,panel);
    rect(out,50,73,348,2,teal);
    label(out,86,87,"ZNALEZIONO DAB PEN",gold,2);
    label(out,86,111,"WRSOWY. KUPIONY ZA KAUCJE.",light,1);
    label(out,86,126,"KAUCJI JUZ NIE ODZYSKASZ.",muted,1);
    label(out,86,156,"A  KONTYNUUJ",teal,1);
}

static void draw_closeup(const Game *game,uint16_t *out)
{
    static const char *titles[]={"","W LODOWCE","TELEWIZOR","MIKROFALOWKA","TABLICA",
                                 "TABLICA KORKOWA","CHOINKA","PUSZKI I BUTELKI","PLANSZOWKI","JBL PARTYBOX"};
    memcpy(out,closeup_pixels[game->view-1],sizeof(world));
    const char *title=titles[game->view];
    label(out,WIDTH-16-(int)strlen(title)*12,13,title,light,2);
    draw_inventory(game,out);
    const char *hint="";
    switch(game->view) {
    case VIEW_FRIDGE:
        for (int i=0;i<3;i++) {
            int x=91+i*90;
            if (game->fridge_slots & (1u<<i))
                fridge_item(out,x,(enum Item)(PIEROGI+i));
            else
                label(out,x+18,125,"PUSTO",0xc638,1);
            if (game->selected==i) {
                rect(out,x+2,150,79,21,0x294c);
                rect(out,x+2,150,79,2,teal);
            }
            const char *name=i==0 ? "PIEROGI" : items[PIEROGI+i];
            label(out,x+8,158,name,0xff39,1);
        }
        hint=game->notice_time>0 ? (game->held==EMPTY ? "TU JEST PUSTO" : "MASZ PELNE RECE") :
             "STRZALKI  WYBOR     A  WEZ LUB ODLOZ";
        break;
    case VIEW_MICROWAVE:
        oven_view(game,out);
        if (game->oven==OVEN_SETUP) hint=game->view_time<.75f ? "ZAMYKANIE DRZWICZEK" :
                                                   game->oven_item==NOTEBOOK ? "USTAWIANIE 00:10" : "USTAWIANIE 00:30";
        else if (game->oven==OVEN_COOKING) hint="PODGRZEWANIE";
        else if (game->oven==OVEN_READY) hint="A  WYJMIJ PIEROGI";
        else hint=game->held==NOTEBOOK ? "A  WLOZ LAPTOP I URUCHOM" :
                  game->held==PIEROGI ? "A  WLOZ PIEROGI I URUCHOM" : "PRZYNIES PIEROGI LUB LAPTOP";
        break;
    case VIEW_TREE: {
        const int lights[][2]={{192,179},{240,157},{207,141},{225,118},{229,88},{259,171},{183,155},{233,186}};
        for (unsigned i=0;i<sizeof(lights)/sizeof(lights[0]);i++) {
            int x=lights[i][0],y=lights[i][1];
            bool bright=((int)(game->view_time*4)+(int)i)%4!=0;
            rect(out,x-2,y-2,5,5,bright ? 0xc4ec : 0x6409);
            rect(out,x-1,y-1,3,3,bright ? 0xff58 : 0xd56d);
        }
        break;
    }
    case VIEW_CANS:
        for (int i=0;i<5;i++) {
            float t=game->view_time*(1.9f+i*.29f)+i*2.7f;
            int x=215+(int)(cosf(t)*(43+i*7)), y=84+(int)(sinf(t*1.6f)*18);
            rect(out,x-2,y-1,2,1,0x9caf);
            rect(out,x+1,y-1,2,1,0x9caf);
            rect(out,x,y,2,2,0x101f);
        }
        break;
    case VIEW_GAMES:
        for (int i=0;i<5;i++) {
            const int y=66+i*26;
            rect(out,65,y,194,20,i==game->selected ? 0x334a : 0x2129);
            label(out,77,y+6,board_games[i],i==game->selected ? gold : muted,1);
        }
        hint=game->notice_time>0 ? "MINIGRA WKROTCE" : "STRZALKI  WYBOR     A  WYBIERZ";
        break;
    case VIEW_SPEAKER:
        label(out,199,62,"MAZIOMO  8 BIT",muted,1);
        for (int i=0;i<MUSIC_TRACKS;i++) {
            int y=79+i*34;
            bool selected=i==game->selected;
            rect(out,196,y,202,25,selected ? 0x3b0f : panel);
            if (selected)
                rect(out,196,y,2,25,teal);
            label(out,205,y+9,music_tracks[i].title,light,1);
            if (game->music_track==i+1)
                for (int bar=0;bar<3;bar++) {
                    int height=3+((int)(game->clock*14)+bar*3)%8;
                    rect(out,376+bar*5,y+18-height,3,height,teal);
                }
        }
        hint=game->music_track==game->selected+1 ? "STRZALKI  WYBOR     A  ZATRZYMAJ" :
                                                   "STRZALKI  WYBOR     A  ODTWORZ";
        break;
    default: break;
    }
    rect(out,12,HEIGHT-25,WIDTH-24,20,panel);
    label(out,20,HEIGHT-19,hint,light,1);
    if (game->oven!=OVEN_SETUP)
        label(out,WIDTH-80,HEIGHT-19,"B  WROC",muted,1);
}

void render(const Game *game, uint16_t *framebuffer)
{
    if (game->game_over) {
        draw_ending(game,framebuffer);
        return;
    }
    if (game->view!=ROOM) {
        draw_closeup(game,framebuffer);
        return;
    }
    bool fade=false;
    for (int i=0;i<prop_count;i++) {
        const Prop *p=&props[i];
        if (p->action==GAMES && game->x<p->x+p->w+1.15f &&
            game->y>p->y-.6f && game->y<p->y+p->d+.6f)
            fade=true;
    }
    bool vape_held=game->held==XLIM;
    bool dab_taken=game->dab_message || game->smoke_time>0;
    if (game->switches!=rendered_switches || game->laptop_slots!=rendered_laptops ||
        fade!=rendered_fade || vape_held!=rendered_vape || dab_taken!=rendered_dab)
        compose(game,fade,vape_held,dab_taken);
    memcpy(framebuffer,world,sizeof(world));
    if (!game->dab_message && game->fire_time<=0 && game->smoke_time<=0)
        draw_interaction_outline(game,framebuffer);
    if (game->jacket_on_floor)
        draw_floor_jacket(game,framebuffer);
    draw_player(game,framebuffer);
    const Prop *p=&props[microwave_index];
    if (game->fire_time>0) {
        draw_fire(game,framebuffer);
        return;
    }
    if (game->smoke_time>0) {
        draw_dab_smoke(game,framebuffer);
        return;
    }
    draw_puffs(game,framebuffer);
    if (game->oven==OVEN_READY) {
        int x=p->sx+p->width/2,y=p->sy-10-((int)(game->clock*3)&1);
        rect(framebuffer,x-4,y-2,9,11,panel);
        rect(framebuffer,x-1,y,3,5,gold);
        rect(framebuffer,x-1,y+6,3,2,gold);
    }
    draw_hud(game,framebuffer);
    if (game->dab_message)
        draw_dab_message(framebuffer);
}
