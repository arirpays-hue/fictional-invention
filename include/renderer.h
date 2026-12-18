#ifndef RENDERER_H
#define RENDERER_H

#include <stdint.h>
#include "game_types.h"

static constexpr int SCREEN_W = 256;
static constexpr int SCREEN_H = 192;

// Layout constants for bottom touch screen
static constexpr int GRID_PIX_SIZE = 144;
static constexpr int GRID_X0       = 56;
static constexpr int GRID_Y0       = 14;
static constexpr int DOCK_Y0       = 166;

void renderTopScreen(const GameState& gs, uint16_t* fb);
void renderBottomScreen(const GameState& gs, uint16_t* fb);

#endif /* RENDERER_H */
