#include "scene.h"
#include "music.h"

#include <math.h>
#include <stddef.h>

static float clamp(float value, float low, float high)
{
    return fminf(high, fmaxf(low, value));
}

bool blocked(float x, float y)
{
    const float radius = .22f;
    if (x < radius || y < radius || x > 10-radius || y > 16-radius)
        return true;

    for (int i = 0; i < prop_count; i++) {
        const Prop *p = &props[i];
        if (!p->solid)
            continue;
        const float dx = x - clamp(x, p->x, p->x+p->w);
        const float dy = y - clamp(y, p->y, p->y+p->d);
        if (dx*dx + dy*dy < radius*radius)
            return true;
    }
    return false;
}

const Prop *prop_at(float x, float y)
{
    const Prop *nearest = NULL;
    float best = 2.f;
    for (int i = 0; i < prop_count; i++) {
        const Prop *p = &props[i];
        if (!p->action || p->alternate)
            continue;
        float target_x = clamp(x, p->x, p->x+p->w);
        float target_y = clamp(y, p->y, p->y+p->d);
        if (p->action == SOFA) {
            target_x = clamp(x, p->x+.3f, p->x+p->w-.3f);
            target_y = p->y+p->d;
        }
        if (p->action == CORK)
            target_x -= .45f;
        float dx = target_x-x, dy = target_y-y;
        float distance = dx*dx + dy*dy;
        const float reach = p->action == CHAIR ? .62f :
                            p->action == LAPTOP || p->action == VAPE ? 1.04f : .94f;
        float score = distance;
        if (p->action == LAPTOP || p->action == VAPE)
            score *= .32f;
        if (p->action == DAB)
            score = 0;
        if (score < best && distance <= reach*reach) {
            best = score;
            nearest = p;
        }
    }
    return nearest;
}

const Prop *seat_laptop(const Prop *seat)
{
    if (!seat || seat->action!=CHAIR)
        return NULL;
    for (int i=0;i<prop_count;i++) {
        const Prop *p=&props[i];
        if (p->action==LAPTOP && fabsf(p->contact_x-seat->contact_x)<1.02f &&
            fabsf(p->contact_y-seat->contact_y)<.55f)
            return p;
    }
    return NULL;
}

static const Prop *seat_vape(const Prop *seat)
{
    if (seat && seat->action==CHAIR)
        for (int i=0;i<prop_count;i++) {
            const Prop *p=&props[i];
            if (p->action==VAPE && fabsf(p->contact_x-seat->contact_x)<1.02f &&
                fabsf(p->contact_y-seat->contact_y)<.55f)
                return p;
        }
    return NULL;
}

const Prop *game_target(const Game *game)
{
    if (!game->seat)
        return prop_at(game->x,game->y);
    const Prop *target=seat_laptop(game->seat);
    if (!target)
        target=seat_vape(game->seat);
    return target ? target : game->seat;
}

void game_init(Game *game)
{
    *game = (Game){.x=2.51f, .y=15.36f, .held=JACKET, .laptop_slots=3, .fridge_slots=7};
}

bool jacket_in_reach(const Game *game)
{
    const float dx=game->x-game->jacket_x, dy=game->y-game->jacket_y;
    return game->jacket_on_floor && dx*dx+dy*dy<=.64f;
}

static void open_view(Game *game, enum View view)
{
    game->view=view;
    game->view_time=0;
    game->selected=0;
}

void game_select(Game *game, int step)
{
    int count=game->view==VIEW_FRIDGE ? 3 : game->view==VIEW_GAMES ? 5 :
              game->view==VIEW_SPEAKER ? MUSIC_TRACKS : 0;
    if (count && step) {
        game->selected=(game->selected+count+(step<0 ? -1 : 1))%count;
        game->notice_time=0;
    }
}

static void exchange(Game *game, enum Item item, unsigned *slots, unsigned bit)
{
    if (game->held==EMPTY && (*slots & bit)) {
        game->held=item;
        *slots &= ~bit;
    } else if (game->held==item && !(*slots & bit)) {
        game->held=EMPTY;
        *slots |= bit;
    } else {
        game->notice_time=1.5f;
    }
}

int oven_duration(enum Item item)
{
    return item==NOTEBOOK ? 10 : 30;
}

static void use_view(Game *game)
{
    switch (game->view) {
    case VIEW_FRIDGE:
        exchange(game,(enum Item)(PIEROGI+game->selected),&game->fridge_slots,1u<<game->selected);
        break;
    case VIEW_MICROWAVE:
        if (game->oven==OVEN_READY) {
            game->oven=OVEN_EMPTY;
            game->oven_item=EMPTY;
            game->notice=MICROWAVE;
            game->notice_time=2.f;
            open_view(game,ROOM);
        } else if (game->oven==OVEN_EMPTY &&
                   (game->held==PIEROGI || game->held==NOTEBOOK)) {
            game->oven_item=game->held;
            game->held=EMPTY;
            game->oven=OVEN_SETUP;
            game->oven_time=1.6f;
            game->view_time=0;
        }
        break;
    case VIEW_GAMES:
        game->notice_time=2.f;
        break;
    case VIEW_SPEAKER:
        game->music_track=game->music_track==game->selected+1 ? 0 : game->selected+1;
        break;
    default:
        break;
    }
}

static void activate(Game *game, const Prop *target)
{
    if (!target)
        return;
    enum Action action = target->action;
    game->notice = action;
    game->notice_time = 0;
    game->cooldown = .13f;
    switch (action) {
    case SOFA:
    case CHAIR:
        game->seat = target;
        break;
    case COMPUTER:
        game->switches ^= 1u << action;
        game->notice_time=2.f;
        break;
    case LAPTOP:
        exchange(game,NOTEBOOK,&game->laptop_slots,1u<<target->seat_direction);
        break;
    case DAB:
        if (game->held==EMPTY)
            game->dab_message=true;
        else
            game->notice_time=1.5f;
        break;
    case VAPE:
        if (game->held==EMPTY) {
            game->held=XLIM;
            game->puff_timer=0;
        } else if (game->held==XLIM) {
            game->held=EMPTY;
        } else {
            game->notice_time=1.5f;
        }
        break;
    case TV: open_view(game,VIEW_TV); break;
    case FRIDGE: open_view(game,VIEW_FRIDGE); break;
    case BOARD: open_view(game,VIEW_BOARD); break;
    case CORK: open_view(game,VIEW_CORK); break;
    case GAMES: open_view(game,VIEW_GAMES); break;
    case TREE: open_view(game,VIEW_TREE); break;
    case CANS: open_view(game,VIEW_CANS); break;
    case SPEAKER:
        open_view(game,VIEW_SPEAKER);
        if (game->music_track)
            game->selected=game->music_track-1;
        break;
    case MICROWAVE: open_view(game,VIEW_MICROWAVE); break;
    default: break;
    }
}

static void update_oven(Game *game,float seconds)
{
    switch (game->oven) {
    case OVEN_SETUP:
        game->oven_time-=seconds;
        if (game->oven_time<=0) {
            game->oven=OVEN_COOKING;
            game->oven_time=(float)oven_duration(game->oven_item);
            open_view(game,ROOM);
        }
        break;
    case OVEN_COOKING:
        game->oven_time-=seconds;
        if (game->oven_time<=0) {
            if (game->oven_item==NOTEBOOK) {
                game->oven=OVEN_EMPTY;
                game->oven_item=EMPTY;
                game->fire_time=FIRE_SECONDS;
                game->pop=true;
                game->notice_time=0;
                game->nearby=NONE;
                open_view(game,ROOM);
            } else {
                game->oven=OVEN_READY;
                game->ding=true;
            }
        }
        break;
    default: break;
    }
}

static void update_puffs(Game *game, float seconds)
{
    Puff *available=NULL;
    for (int i=0;i<PUFF_COUNT;i++) {
        Puff *p=&game->puffs[i];
        if (p->active) {
            p->age+=seconds;
            p->active=p->age<PUFF_SECONDS;
        }
        if (!p->active)
            available=p;
    }
    if (game->held!=XLIM)
        return;
    game->puff_timer-=seconds;
    if (game->puff_timer<=0 && available) {
        const Prop *seat=game->seat;
        *available=(Puff){
            .x=seat ? seat->contact_x : game->x,
            .y=seat ? seat->contact_y : game->y,
            .direction=seat ? seat->seat_direction : game->direction,
            .active=true
        };
        game->puff_timer=1.65f;
    }
}

void game_tick(Game *game, float dx, float dy, float seconds, bool interact, bool back)
{
    seconds = fmaxf(0,seconds);
    game->ding=false;
    game->pop=false;
    game->clock=fmodf(game->clock+seconds,60);
    if (game->game_over) {
        if (interact)
            game_init(game);
        return;
    }
    if (game->fire_time>0) {
        game->music_track=0;
        game->fire_time=fmaxf(0,game->fire_time-seconds);
        game->game_over=game->fire_time==0;
        return;
    }
    if (game->dab_message) {
        if (interact) {
            game->dab_message=false;
            game->smoke_time=SMOKE_SECONDS;
        }
        return;
    }
    if (game->smoke_time>0) {
        game->music_track=0;
        game->smoke_time=fmaxf(0,game->smoke_time-seconds);
        game->game_over=game->smoke_time==0;
        return;
    }
    update_puffs(game,seconds);
    game->view_time+=seconds;
    game->notice_time -= seconds;
    game->cooldown -= seconds;
    update_oven(game,seconds);
    if (game->fire_time>0)
        return;
    if (game->view!=ROOM) {
        if (game->oven==OVEN_SETUP)
            return;
        if (back) {
            open_view(game,ROOM);
            game->notice_time=0;
        } else if (interact && game->cooldown<=0) {
            use_view(game);
            game->cooldown=.13f;
        }
        return;
    }
    if (back) {
        if (game->seat) {
            game->seat=NULL;
            game->nearby=NONE;
            return;
        }
        if (game->held==JACKET) {
            game->jacket_on_floor=true;
            game->jacket_x=game->x;
            game->jacket_y=game->y;
            game->held=EMPTY;
            game->notice_time=0;
            return;
        }
        if (game->held==EMPTY && jacket_in_reach(game)) {
            game->jacket_on_floor=false;
            game->held=JACKET;
            game->notice_time=0;
            return;
        }
    }
    seconds=fminf(seconds,.04f);
    bool input = dx != 0 || dy != 0;
    if (input) {
        if (game->seat)
            game->notice_time = 0;
        game->seat = NULL;
        game->direction = fabsf(dx) > fabsf(dy) ? (dx > 0 ? 1 : 3) : (dy > 0 ? 2 : 0);
        // Invert the isometric projection so the D-pad follows the screen.
        float world_x = dx*.5f - dy;
        float world_y = dx*.5f + dy;
        const float distance = hypotf(world_x,world_y);
        const float step = 3.9f*seconds/distance;
        float x = game->x + world_x*step, y = game->y + world_y*step;
        if (!blocked(x,game->y))
            game->x = x;
        if (!blocked(game->x,y))
            game->y = y;
        game->stride += seconds*11;
        game->frame = (int)game->stride % 4;
        if (game->stride >= 4)
            game->stride -= 4;
    } else {
        game->frame = 0;
        game->stride = 0;
    }
    const Prop *target=game_target(game);
    game->nearby = target ? target->action : NONE;
    if (interact && game->cooldown <= 0)
        activate(game,target);
}
