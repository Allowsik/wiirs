ifndef DEVKITPPC
$(error Set DEVKITPPC and DEVKITPRO or open the devkitPro shell)
endif

CC := $(DEVKITPPC)/bin/powerpc-eabi-gcc
ELF2DOL := $(DEVKITPRO)/tools/bin/elf2dol
MACHDEP := -DGEKKO -mrvl -mcpu=750 -meabi -mhard-float
CFLAGS := -O2 -Wall -Wextra -Werror -std=gnu11 $(MACHDEP)
CPPFLAGS := -I$(DEVKITPRO)/libogc/include
LDLIBS := -L$(DEVKITPRO)/libogc/lib/wii -lwiiuse -lbte -lasnd -logc -lm
SOURCES := source/wii.c source/game.c source/render.c source/art_data.c source/closeup_data.c source/music.c
APP := apps/wrs-mini-simulator

.PHONY: all art
all: $(APP)/boot.dol

$(APP)/boot.dol: wrs-mini-simulator.elf
	$(ELF2DOL) $< $@

wrs-mini-simulator.elf: $(SOURCES) source/scene.h source/music.h source/gx_tiles.h $(wildcard source/*_pcm.inc)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDLIBS) -o $@

art:
	python tools/art.py
