#ifndef GAME_ENGINE_H
#define GAME_ENGINE_H

#include "game_types.h"
#include "assets_sfx.h"

const TheaterInfo& getTheaterInfo(int idx);
int getTheaterCount();

void playNdsSfx(const GameState& gs, const NdsSfx8& clip, uint8_t vol = 100);
void startOceanAmbience(const GameState& gs);

void initGame(GameState& gs, int stage, uint32_t seed);
void updateGameFrame(GameState& gs);
void fireAtCell(GameState& gs, int col, int row);
void cycleWeapon(GameState& gs, int dir);
void toggleFleetView(GameState& gs);
void rotatePlayerShipAt(GameState& gs, int col, int row);
bool isShipSunk(const NavalShip& s, const uint8_t board[MAX_GRID][MAX_GRID]);
bool shipContains(const NavalShip& s, int c, int r);
int  countAliveShips(const NavalShip* ships, int count, const uint8_t board[MAX_GRID][MAX_GRID]);

#endif /* GAME_ENGINE_H */
