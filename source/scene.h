#ifndef WRS_SCENE_H
#define WRS_SCENE_H

#include <stdbool.h>
#include <stdint.h>

enum { WIDTH = 448, HEIGHT = 252, ORIGIN_X = 185, ORIGIN_Y = 56, TILE_WIDTH = 13 };
enum { TITLE_WIDTH = 130, TITLE_HEIGHT = 35 };
enum Action { NONE, SOFA, TV, COMPUTER, FRIDGE, BOARD, GAMES, CHAIR,
              CORK, TREE, CANS, MICROWAVE, LAPTOP, DAB, VAPE, SPEAKER, ACTION_COUNT };
enum View { ROOM, VIEW_FRIDGE, VIEW_TV, VIEW_MICROWAVE, VIEW_BOARD,
            VIEW_CORK, VIEW_TREE, VIEW_CANS, VIEW_GAMES, VIEW_SPEAKER, VIEW_COUNT };
enum Item { EMPTY, PIEROGI, MONSTER, MARYJKA, NOTEBOOK, XLIM, JACKET };
enum Oven { OVEN_EMPTY, OVEN_SETUP, OVEN_COOKING, OVEN_READY };
#define FIRE_SECONDS 3.6f
#define SMOKE_SECONDS 4.5f
#define PUFF_SECONDS 2.8f
enum { PUFF_COUNT = 3 };

typedef struct {
    float x, y, age;
    int direction;
    bool active;
} Puff;

typedef struct {
    float x, y, w, d;
    float contact_x, contact_y;
    int sx, sy, width, height;
    enum Action action;
    bool solid;
    bool alternate;
    int seat_direction;
    const uint16_t *pixels;
} Prop;

typedef struct {
    float x, y, stride, cooldown, notice_time, clock, view_time, oven_time, fire_time;
    int direction, frame, selected;
    int music_track;
    enum Action nearby, notice;
    enum View view;
    enum Oven oven;
    enum Item held, oven_item;
    unsigned switches, laptop_slots, fridge_slots;
    bool ding, pop, game_over;
    bool dab_message;
    bool jacket_on_floor;
    float jacket_x, jacket_y;
    float smoke_time, puff_timer;
    Puff puffs[PUFF_COUNT];
    const Prop *seat;
} Game;

extern const uint16_t room_pixels[];
extern const uint16_t title_pixels[TITLE_WIDTH*TITLE_HEIGHT];
extern const uint16_t avatar_pixels[4][4][14*23];
extern const uint16_t seated_pixels[4][14*23];
extern const uint16_t closeup_pixels[VIEW_COUNT-1][WIDTH*HEIGHT];
extern const unsigned char microwave_sound[];
extern const unsigned char microwave_pop[];
extern const Prop props[];
extern const int prop_count, table_index, microwave_index, dab_index;

void game_init(Game *game);
void game_tick(Game *game, float dx, float dy, float seconds, bool interact, bool back);
void game_select(Game *game, int step);
int oven_duration(enum Item item);
bool blocked(float x, float y);
bool jacket_in_reach(const Game *game);
const Prop *prop_at(float x, float y);
const Prop *seat_laptop(const Prop *seat);
const Prop *game_target(const Game *game);
void render(const Game *game, uint16_t *framebuffer);

#endif
