BLOCKSDS ?= /opt/blocksds/core

NAME          := naval_battleship_nds
GAME_TITLE    := Naval Battleship
GAME_SUBTITLE := Living Maritime HD
GAME_AUTHOR   := Sonify Naval NDS

ifneq ($(wildcard icon.bmp),)
GAME_ICON     := icon.bmp
endif

SOURCEDIRS    := source
INCLUDEDIRS   := include
LIBS          := -lnds9 -lm

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
