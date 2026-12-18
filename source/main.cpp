#include <nds.h>
#include <string.h>
#include "game_types.h"
#include "game_engine.h"
#include "renderer.h"

static uint16_t backMain[SCREEN_W * SCREEN_H];
static uint16_t backSub[SCREEN_W * SCREEN_H];
static GameState gs;

int main(void) {
    // Configure dual 16-bit Direct-Color Bitmap screens (256x192 each)
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    lcdMainOnBottom();

    int bgMain = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    int bgSub  = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    uint16_t* fbMain = bgGetGfxPtr(bgMain);
    uint16_t* fbSub  = bgGetGfxPtr(bgSub);

    soundEnable();

    memset(&gs, 0, sizeof(gs));
    gs.phase = PHASE_TITLE;
    gs.stage = 1;
    gs.audioOn = 1;
    gs.sandboxArsenal = 0;

    uint32_t entropy = 0x5A17F321u;

    while (1) {
        scanKeys();
        uint32_t down = keysDown();
        touchPosition touch;
        touchRead(&touch);
        entropy = entropy * 1664525u + 1013904223u + gs.frame + touch.px;

        if (gs.phase == PHASE_TITLE) {
            if (down & (KEY_A | KEY_START)) {
                initGame(gs, 1, entropy);
            } else if (down & KEY_TOUCH) {
                if (touch.py >= 22 && touch.py <= 56) {
                    initGame(gs, 1, entropy);
                } else if (touch.py >= 66 && touch.py <= 96) {
                    gs.sandboxArsenal = gs.sandboxArsenal ? 0 : 1;
                } else if (touch.py >= 104 && touch.py <= 130) {
                    gs.audioOn = gs.audioOn ? 0 : 1;
                }
            }
        } else if (gs.phase == PHASE_VICTORY || gs.phase == PHASE_DEFEAT) {
            if (down & (KEY_A | KEY_START | KEY_TOUCH)) {
                int nextStg = (gs.phase == PHASE_VICTORY) ? (gs.stage + 1) : gs.stage;
                initGame(gs, nextStg, entropy);
            }
        } else {
            // D-Pad Cursor Navigation
            if (down & KEY_LEFT)  gs.cursorC = (uint8_t)((gs.cursorC + gs.gridSize - 1) % gs.gridSize);
            if (down & KEY_RIGHT) gs.cursorC = (uint8_t)((gs.cursorC + 1) % gs.gridSize);
            if (down & KEY_UP)    gs.cursorR = (uint8_t)((gs.cursorR + gs.gridSize - 1) % gs.gridSize);
            if (down & KEY_DOWN)  gs.cursorR = (uint8_t)((gs.cursorR + 1) % gs.gridSize);

            if (down & KEY_A) fireAtCell(gs, gs.cursorC, gs.cursorR);
            if (down & KEY_B) gs.activeWeapon = WPN_CANNON;
            if (down & KEY_X) cycleWeapon(gs, 1);
            if (down & (KEY_L | KEY_R | KEY_Y)) toggleFleetView(gs);
            if (down & KEY_SELECT) {
                gs.audioOn = gs.audioOn ? 0 : 1;
                startOceanAmbience(gs);
            }
            if (down & KEY_START) {
                gs.phase = PHASE_TITLE;
            }

            // Stylus Touch Controls (Grid + Side Fleet Toggle + 6-Weapon Dock)
            if (down & KEY_TOUCH) {
                int cell = GRID_PIX_SIZE / gs.gridSize;
                int span = cell * gs.gridSize;
                if (touch.py >= DOCK_Y0) {
                    int idx = (touch.px - 4) / 42;
                    if (idx >= 0 && idx < 6) {
                        WeaponKind w = (WeaponKind)idx;
                        bool ok = (w == WPN_CANNON) ||
                                  (w == WPN_SONAR     && gs.sonarCharges > 0) ||
                                  (w == WPN_TORPEDO   && gs.torpedoCharges > 0) ||
                                  (w == WPN_SALVO     && gs.salvoCharges > 0) ||
                                  (w == WPN_JETS      && gs.jetsCharges > 0) ||
                                  (w == WPN_SATELLITE && gs.satCharges > 0);
                        if (ok) gs.activeWeapon = w;
                    }
                } else if (touch.px >= 206 && touch.px <= 252 && touch.py >= 16 && touch.py <= 40) {
                    toggleFleetView(gs);
                } else if (touch.px >= GRID_X0 && touch.px < GRID_X0 + span &&
                           touch.py >= GRID_Y0 && touch.py < GRID_Y0 + span) {
                    int tc = (touch.px - GRID_X0) / cell;
                    int tr = (touch.py - GRID_Y0) / cell;
                    fireAtCell(gs, tc, tr);
                }
            }
        }

        updateGameFrame(gs);
        renderTopScreen(gs, backSub);
        renderBottomScreen(gs, backMain);

        swiWaitForVBlank();
        DC_FlushRange(backMain, sizeof(backMain));
        DC_FlushRange(backSub,  sizeof(backSub));
        dmaCopy(backMain, fbMain, sizeof(backMain));
        dmaCopy(backSub,  fbSub,  sizeof(backSub));
    }

    return 0;
}
