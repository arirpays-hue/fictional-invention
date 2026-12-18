#include "renderer.h"
#include "assets_gfx.h"
#include "font5x7.h"
#include "game_engine.h"
#include <nds.h>
#include <stdio.h>
#include <string.h>

static inline uint16_t makeRgb15(int r, int g, int b) {
    if (r < 0) r = 0; else if (r > 31) r = 31;
    if (g < 0) g = 0; else if (g > 31) g = 31;
    if (b < 0) b = 0; else if (b > 31) b = 31;
    return (uint16_t)(0x8000 | (b << 10) | (g << 5) | r);
}

static inline uint16_t blend50(uint16_t a, uint16_t b) {
    int ar = a & 31, ag = (a >> 5) & 31, ab = (a >> 10) & 31;
    int br = b & 31, bg = (b >> 5) & 31, bb = (b >> 10) & 31;
    return (uint16_t)(0x8000 | (((ab + bb) >> 1) << 10) | (((ag + bg) >> 1) << 5) | ((ar + br) >> 1));
}

static void fillRect(uint16_t* fb, int x, int y, int w, int h, uint16_t col) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    for (int row = y; row < y + h; row++) {
        uint16_t* dst = fb + row * SCREEN_W + x;
        for (int i = 0; i < w; i++) dst[i] = col;
    }
}

static void drawRectOutline(uint16_t* fb, int x, int y, int w, int h, uint16_t col) {
    fillRect(fb, x, y, w, 1, col);
    fillRect(fb, x, y + h - 1, w, 1, col);
    fillRect(fb, x, y, 1, h, col);
    fillRect(fb, x + w - 1, y, 1, h, col);
}

static void drawText(uint16_t* fb, int x, int y, const char* txt, uint16_t col) {
    int cx = x;
    uint8_t rows[7];
    for (int i = 0; txt[i] != '\0'; i++) {
        if (cx > SCREEN_W - 6) break;
        getGlyph5x7(txt[i], rows);
        for (int r = 0; r < 7; r++) {
            int py = y + r;
            if (py < 0 || py >= SCREEN_H) continue;
            uint8_t bits = rows[r];
            for (int c = 0; c < 5; c++) {
                if (bits & (1 << (4 - c))) {
                    int px = cx + c;
                    if (px >= 0 && px < SCREEN_W) fb[py * SCREEN_W + px] = col;
                }
            }
        }
        cx += 6;
    }
}

static void blitSprite(uint16_t* fb, const NdsSprite16& spr, int cx, int cy, bool rot90 = false, bool flipX = false, bool semi = false) {
    int dw = rot90 ? spr.height : spr.width;
    int dh = rot90 ? spr.width  : spr.height;
    int x0 = cx - dw / 2;
    int y0 = cy - dh / 2;
    for (int dy = 0; dy < dh; dy++) {
        int py = y0 + dy;
        if (py < 0 || py >= SCREEN_H) continue;
        for (int dx = 0; dx < dw; dx++) {
            int px = x0 + dx;
            if (px < 0 || px >= SCREEN_W) continue;
            int sx = rot90 ? dy : (flipX ? (spr.width - 1 - dx) : dx);
            int sy = rot90 ? (spr.height - 1 - dx) : dy;
            uint16_t p = spr.pixels[sy * spr.width + sx];
            if (p & 0x8000) {
                fb[py * SCREEN_W + px] = semi ? blend50(fb[py * SCREEN_W + px], p) : p;
            }
        }
    }
}

static void blitSpriteScaled(uint16_t* fb, const NdsSprite16& spr, int x0, int y0, int dstW, int dstH, bool rot90) {
    if (dstW <= 0 || dstH <= 0) return;
    for (int dy = 0; dy < dstH; dy++) {
        int py = y0 + dy;
        if (py < 0 || py >= SCREEN_H) continue;
        for (int dx = 0; dx < dstW; dx++) {
            int px = x0 + dx;
            if (px < 0 || px >= SCREEN_W) continue;
            int sx, sy;
            if (!rot90) {
                sx = (dx * spr.width) / dstW;
                sy = (dy * spr.height) / dstH;
            } else {
                sx = (dy * spr.width) / dstH;
                sy = ((dstW - 1 - dx) * spr.height) / dstW;
            }
            uint16_t p = spr.pixels[sy * spr.width + sx];
            if (p & 0x8000) fb[py * SCREEN_W + px] = p;
        }
    }
}

static const NdsSprite16& getShipSprite(WarshipClass cls, bool isEnemy, bool sunk) {
    if (sunk) {
        switch (cls) {
            case SHIP_CARRIER:    return spr_sunk_carrier;
            case SHIP_BATTLESHIP: return spr_sunk_battle;
            case SHIP_DESTROYER:  return spr_sunk_destroy;
            case SHIP_SUBMARINE:  return spr_sunk_sub;
            case SHIP_CORVETTE:   return spr_sunk_corv;
            default:              return spr_sunk_gunboat;
        }
    }
    if (isEnemy) {
        switch (cls) {
            case SHIP_CARRIER:    return spr_e_carrier;
            case SHIP_BATTLESHIP: return spr_e_battleship;
            case SHIP_DESTROYER:  return spr_e_destroyer;
            case SHIP_SUBMARINE:  return spr_e_submarine;
            case SHIP_CORVETTE:   return spr_e_corvette;
            default:              return spr_e_gunboat;
        }
    }
    switch (cls) {
        case SHIP_CARRIER:    return spr_p_carrier;
        case SHIP_BATTLESHIP: return spr_p_battleship;
        case SHIP_DESTROYER:  return spr_p_destroyer;
        case SHIP_SUBMARINE:  return spr_p_submarine;
        case SHIP_CORVETTE:   return spr_p_corvette;
        default:              return spr_p_gunboat;
    }
}

static void drawLivingOceanBg(const GameState& gs, uint16_t* fb, int maxY) {
    const TheaterInfo& th = getTheaterInfo(gs.theaterIdx);
    const NdsSprite16* sb = &tex_seabed_trop;
    if (th.biome == BIOME_ARCTIC)   sb = &tex_seabed_arctic;
    if (th.biome == BIOME_VOLCANIC) sb = &tex_seabed_volc;
    if (th.biome == BIOME_BIOLUM)   sb = &tex_seabed_biolum;

    int offX = (int)(gs.frame >> 2) & 63;
    int offY = (int)(gs.frame >> 3) & 63;
    for (int y = 0; y < maxY; y++) {
        int sby = (y & 63) * 64;
        int ocy = ((y + offY) & 63) * 64;
        uint16_t* row = fb + y * SCREEN_W;
        for (int x = 0; x < SCREEN_W; x++) {
            uint16_t sea  = sb->pixels[sby + (x & 63)];
            uint16_t wave = tex_ocean_deep.pixels[ocy + ((x + offX) & 63)];
            row[x] = blend50(blend50(sea, wave), th.tintRgb15);
        }
    }
}

static void drawWeatherOverlay(const GameState& gs, uint16_t* fb, int maxY) {
    const TheaterInfo& th = getTheaterInfo(gs.theaterIdx);
    if (th.weather == WEATHER_STORM) {
        uint16_t rainCol = makeRgb15(20, 25, 30);
        for (int i = 0; i < 28; i++) {
            int rx = (i * 37 + (int)(gs.frame * 3)) % SCREEN_W;
            int ry = (i * 29 + (int)(gs.frame * 5)) % maxY;
            if (ry + 3 < maxY && rx > 2) {
                fb[ry * SCREEN_W + rx] = rainCol;
                fb[(ry + 2) * SCREEN_W + (rx - 1)] = rainCol;
            }
        }
    } else if (th.weather == WEATHER_SNOW) {
        uint16_t snowCol = makeRgb15(30, 31, 31);
        for (int i = 0; i < 24; i++) {
            int sx = (i * 41 + (int)(gs.frame / 2)) % SCREEN_W;
            int sy = (i * 23 + (int)(gs.frame)) % maxY;
            fb[sy * SCREEN_W + sx] = snowCol;
        }
    }
}

void renderTopScreen(const GameState& gs, uint16_t* fb) {
    const TheaterInfo& th = getTheaterInfo(gs.theaterIdx);
    uint16_t bgDark = makeRgb15(1, 5, 10);
    uint16_t panel  = makeRgb15(3, 9, 16);
    uint16_t border = makeRgb15(7, 19, 27);
    uint16_t white  = makeRgb15(31, 31, 31);
    uint16_t gold   = makeRgb15(31, 26, 8);
    uint16_t cyan   = makeRgb15(10, 28, 31);
    uint16_t green  = makeRgb15(8, 29, 18);
    uint16_t red    = makeRgb15(31, 10, 10);

    if (gs.phase == PHASE_TITLE) {
        drawLivingOceanBg(gs, fb, SCREEN_H);
        blitSprite(fb, spr_p_carrier, 128, 108);
        blitSprite(fb, spr_fighter_jet, 64 + ((gs.frame >> 1) % 128), 64);
        fillRect(fb, 18, 14, 220, 38, bgDark);
        drawRectOutline(fb, 18, 14, 220, 38, cyan);
        drawText(fb, 46, 22, "NAVAL BATTLESHIP HD", gold);
        drawText(fb, 54, 36, "NINTENDO DS EDITION", white);
        fillRect(fb, 24, 152, 208, 28, bgDark);
        drawRectOutline(fb, 24, 152, 208, 28, border);
        char bbuf[36];
        snprintf(bbuf, sizeof(bbuf), "BEST SCORE: %d", gs.bestScore);
        drawText(fb, 66, 162, bbuf, cyan);
        return;
    }

    fillRect(fb, 0, 0, SCREEN_W, SCREEN_H, bgDark);

    // Header Bar
    fillRect(fb, 4, 4, 248, 26, panel);
    drawRectOutline(fb, 4, 4, 248, 26, border);
    char line1[44];
    snprintf(line1, sizeof(line1), "STG %d - %s", gs.stage, th.name);
    drawText(fb, 10, 9, line1, gold);
    int acc = gs.shotsFired > 0 ? (gs.totalHits * 100) / gs.shotsFired : 100;
    snprintf(line1, sizeof(line1), "SCR:%d  STRK:%d  ACC:%d%%", gs.score, gs.hitStreak, acc);
    drawText(fb, 10, 20, line1, cyan);

    // Left Panel: Opposite Fleet Mini Radar (96x96)
    fillRect(fb, 4, 34, 104, 114, panel);
    drawRectOutline(fb, 4, 34, 104, 114, border);
    drawText(fb, 10, 38, gs.showPlayerBoard ? "ENEMY RADAR" : "YOUR FLEET", gs.showPlayerBoard ? red : green);

    int n = gs.gridSize;
    int mCell = 90 / n;
    int mx0 = 11, my0 = 50;
    for (int r = 0; r < n; r++) {
        for (int c = 0; c < n; c++) {
            uint8_t st = gs.showPlayerBoard ? gs.enemyFog[r][c] : gs.playerHits[r][c];
            uint16_t col = makeRgb15(2, 10, 16);
            if (!gs.showPlayerBoard) {
                for (int si = 0; si < gs.playerShipCount; si++) {
                    if (shipContains(gs.playerShips[si], c, r)) { col = makeRgb15(14, 18, 22); break; }
                }
            }
            if (st == 1) col = makeRgb15(6, 15, 22);
            if (st == 2) col = red;
            if (st == 3) col = gold;
            fillRect(fb, mx0 + c * mCell, my0 + r * mCell, mCell - 1, mCell - 1, col);
        }
    }

    // Right Panel: Fleet Status Roster
    fillRect(fb, 112, 34, 140, 114, panel);
    drawRectOutline(fb, 112, 34, 140, 114, border);
    int eAlive = countAliveShips(gs.enemyShips, gs.enemyShipCount, gs.enemyFog);
    int pAlive = countAliveShips(gs.playerShips, gs.playerShipCount, gs.playerHits);
    snprintf(line1, sizeof(line1), "ENEMY:%d/%d  YOU:%d/%d", eAlive, gs.enemyShipCount, pAlive, gs.playerShipCount);
    drawText(fb, 118, 38, line1, white);

    for (int i = 0; i < gs.enemyShipCount && i < 7; i++) {
        bool sunk = isShipSunk(gs.enemyShips[i], gs.enemyFog);
        int ry = 52 + i * 13;
        drawText(fb, 118, ry, gs.enemyShips[i].name, sunk ? makeRgb15(12, 12, 14) : cyan);
        for (int k = 0; k < gs.enemyShips[i].length; k++) {
            fillRect(fb, 196 + k * 9, ry + 1, 7, 5, sunk ? red : green);
        }
    }

    // Bottom Tactical Radio Banner
    fillRect(fb, 4, 152, 248, 36, panel);
    drawRectOutline(fb, 4, 152, 248, 36, gs.playerTurn ? green : red);
    drawText(fb, 10, 158, gs.statusMsg, gold);
    drawText(fb, 10, 172, gs.radioMsg, white);
}

void renderBottomScreen(const GameState& gs, uint16_t* fb) {
    uint16_t dark  = makeRgb15(1, 5, 10);
    uint16_t panel = makeRgb15(3, 10, 18);
    uint16_t white = makeRgb15(31, 31, 31);
    uint16_t gold  = makeRgb15(31, 26, 8);
    uint16_t cyan  = makeRgb15(10, 28, 31);
    uint16_t green = makeRgb15(8, 29, 18);
    uint16_t red   = makeRgb15(31, 10, 10);

    if (gs.phase == PHASE_TITLE) {
        fillRect(fb, 0, 0, SCREEN_W, SCREEN_H, dark);
        // Play Campaign Button
        fillRect(fb, 28, 22, 200, 34, makeRgb15(4, 16, 26));
        drawRectOutline(fb, 28, 22, 200, 34, cyan);
        drawText(fb, 68, 35, "START CAMPAIGN", gold);

        // Full Arsenal Toggle Button
        fillRect(fb, 28, 66, 200, 30, panel);
        drawRectOutline(fb, 28, 66, 200, 30, gs.sandboxArsenal ? green : cyan);
        drawText(fb, 42, 77, gs.sandboxArsenal ? "ARSENAL: FULL UNLOCK" : "ARSENAL: CAMPAIGN", gs.sandboxArsenal ? green : white);

        // Audio Toggle Button
        fillRect(fb, 28, 104, 200, 26, panel);
        drawRectOutline(fb, 28, 104, 200, 26, cyan);
        drawText(fb, 68, 113, gs.audioOn ? "AUDIO: ENABLED" : "AUDIO: MUTED", white);

        // Controls Summary
        drawText(fb, 22, 144, "STYLUS/A: FIRE  B: CANCEL", cyan);
        drawText(fb, 22, 158, "L/R: FLEET VIEW X: WEAPON", cyan);
        drawText(fb, 22, 172, "TAP START OR PRESS A!", gold);
        return;
    }

    int shakeX = (gs.shakeFrames > 0) ? ((gs.frame & 1) ? 2 : -2) : 0;
    int shakeY = (gs.shakeFrames > 0) ? ((gs.frame & 2) ? 1 : -1) : 0;

    drawLivingOceanBg(gs, fb, DOCK_Y0);

    // Corner Biome Islands
    const TheaterInfo& th = getTheaterInfo(gs.theaterIdx);
    const NdsSprite16* isl = &spr_island_trop;
    if (th.biome == BIOME_ARCTIC)   isl = &spr_island_ice;
    if (th.biome == BIOME_VOLCANIC) isl = &spr_island_volc;
    blitSprite(fb, *isl, 20, 24);
    blitSprite(fb, *isl, 236, 142);

    // Ambient Marine Wildlife (Underwater whales/sharks/dolphins)
    for (int i = 0; i < 6; i++) {
        const AmbientCritter& cr = gs.critters[i];
        if (cr.kind == 3) continue; // Birds rendered above ships
        const NdsSprite16& sp = (cr.kind == 0) ? spr_whale : ((cr.kind == 1) ? spr_shark : spr_dolphin);
        blitSprite(fb, sp, (int)cr.x, (int)cr.y, false, cr.vx < 0.0f, true);
    }

    // Tactical Ocean Grid
    int n = gs.gridSize;
    int cell = GRID_PIX_SIZE / n;
    int gx0 = GRID_X0 + shakeX;
    int gy0 = GRID_Y0 + shakeY;
    int span = cell * n;

    uint16_t gridLine = makeRgb15(6, 20, 26);
    for (int i = 0; i <= n; i++) {
        fillRect(fb, gx0 + i * cell, gy0, 1, span + 1, gridLine);
        fillRect(fb, gx0, gy0 + i * cell, span + 1, 1, gridLine);
    }
    drawRectOutline(fb, gx0 - 1, gy0 - 1, span + 3, span + 3, gs.showPlayerBoard ? green : cyan);

    // Column & Row Labels
    char ch[2] = {0, 0};
    for (int i = 0; i < n; i++) {
        ch[0] = (char)('A' + i);
        drawText(fb, gx0 + i * cell + cell / 2 - 2, gy0 - 10, ch, cyan);
        ch[0] = (char)('1' + i);
        drawText(fb, gx0 - 10, gy0 + i * cell + cell / 2 - 3, ch, cyan);
    }

    // Render Ships (Player Fleet or Sunk Enemy Ships)
    const NavalShip* ships = gs.showPlayerBoard ? gs.playerShips : gs.enemyShips;
    int shipCount = gs.showPlayerBoard ? gs.playerShipCount : gs.enemyShipCount;
    const uint8_t (*board)[MAX_GRID] = gs.showPlayerBoard ? gs.playerHits : gs.enemyFog;

    for (int i = 0; i < shipCount; i++) {
        const NavalShip& s = ships[i];
        bool sunk = isShipSunk(s, board);
        if (!gs.showPlayerBoard && !sunk) continue;
        int sx = gx0 + s.col * cell + 1;
        int sy = gy0 + s.row * cell + 1;
        int sw = (s.horizontal ? s.length * cell : cell) - 2;
        int sh = (s.horizontal ? cell : s.length * cell) - 2;
        const NdsSprite16& spr = getShipSprite(s.cls, !gs.showPlayerBoard, sunk);
        blitSpriteScaled(fb, spr, sx, sy, sw, sh, !s.horizontal);
    }

    // Render Sea Features (Revealed Mines & Floating Supply Crates)
    if (!gs.showPlayerBoard) {
        for (int i = 0; i < gs.featureCount; i++) {
            const SeaFeature& f = gs.features[i];
            if (f.triggered || !f.revealed) continue;
            int cx = gx0 + f.col * cell + cell / 2;
            int cy = gy0 + f.row * cell + cell / 2;
            blitSprite(fb, f.kind == 0 ? spr_sea_mine : spr_supply_crate, cx, cy);
        }
    }

    // Render Hits (Flickering Fire), Misses (Foam Ring), Sonar Locks
    const NdsSprite16& fireFrame = ((gs.frame >> 3) & 1) ? spr_fire_0 : spr_fire_1;
    for (int r = 0; r < n; r++) {
        for (int c = 0; c < n; c++) {
            uint8_t st = board[r][c];
            int cx = gx0 + c * cell + cell / 2;
            int cy = gy0 + r * cell + cell / 2;
            if (st == 1) {
                blitSprite(fb, spr_miss_ring, cx, cy, false, false, true);
            } else if (st == 2) {
                blitSprite(fb, fireFrame, cx, cy);
            } else if (st == 3) {
                drawRectOutline(fb, gx0 + c * cell + 2, gy0 + r * cell + 2, cell - 4, cell - 4, gold);
            }
        }
    }

    // Cursor Reticle
    int curX = gx0 + gs.cursorC * cell;
    int curY = gy0 + gs.cursorR * cell;
    drawRectOutline(fb, curX + 1, curY + 1, cell - 2, cell - 2, gold);

    // Active Missiles
    for (int i = 0; i < 8; i++) {
        const ActiveMissile& m = gs.missiles[i];
        if (!m.active) continue;
        float mx = m.startX + ((m.targetC + 0.5f) - m.startX) * m.progress;
        float my = m.startY + ((m.targetR + 0.5f) - m.startY) * m.progress;
        int px = gx0 + (int)(mx * cell);
        int py = gy0 + (int)(my * cell);
        blitSprite(fb, spr_missile, px, py, true, false, false);
    }

    // Active Torpedo
    if (gs.torpedo.active) {
        int px = gx0 + gs.torpedo.col * cell + cell / 2;
        int py = gy0 + (int)(gs.torpedo.curRow * cell);
        blitSprite(fb, spr_torpedo, px, py, true, false, false);
    }

    // Active Fighter Jets
    if (gs.jets.active) {
        int px = gx0 + (int)((gs.jets.progress * (n + 2) - 1.0f) * cell);
        int py = gy0 + gs.jets.row * cell + cell / 2;
        blitSprite(fb, gs.jets.isEnemy ? spr_enemy_jet : spr_fighter_jet, px, py);
    }

    // Active Explosions, Splashes, Sonar & Satellite Beams
    for (int i = 0; i < MAX_VFX; i++) {
        const ActiveVfx& v = gs.vfx[i];
        if (!v.active) continue;
        int px = gx0 + (int)(v.gx * cell);
        int py = gy0 + (int)(v.gy * cell);
        if (v.kind == 0) {
            blitSprite(fb, spr_explosion, px, py);
        } else if (v.kind == 1) {
            blitSprite(fb, spr_splash, px, py);
        } else if (v.kind == 2) {
            int rad = (int)(v.progress * cell * 2.2f);
            drawRectOutline(fb, px - rad, py - rad, rad * 2, rad * 2, green);
        } else if (v.kind == 3) {
            int sy = gy0 + (int)(v.progress * span);
            fillRect(fb, gx0, sy, span, 3, cyan);
        }
    }

    // Aerial Seagulls & Weather
    for (int i = 0; i < 6; i++) {
        if (gs.critters[i].kind == 3) {
            blitSprite(fb, spr_seagull, (int)gs.critters[i].x, (int)gs.critters[i].y, false, gs.critters[i].vx < 0.0f);
        }
    }
    drawWeatherOverlay(gs, fb, DOCK_Y0);

    // Side Quick-Toggle Button ("FLEET" / "ENEMY")
    fillRect(fb, 206, 16, 46, 24, panel);
    drawRectOutline(fb, 206, 16, 46, 24, gs.showPlayerBoard ? green : red);
    drawText(fb, 211, 24, gs.showPlayerBoard ? "ENEMY" : "FLEET", white);

    // Bottom 6-Weapon Tactical Arsenal Dock (y = 166..191)
    fillRect(fb, 0, DOCK_Y0, SCREEN_W, SCREEN_H - DOCK_Y0, dark);
    const char* labels[6] = {"GUN", "SNR", "TRP", "SLV", "JET", "SAT"};
    const int charges[6]  = {9, gs.sonarCharges, gs.torpedoCharges, gs.salvoCharges, gs.jetsCharges, gs.satCharges};
    for (int i = 0; i < 6; i++) {
        int bx = 4 + i * 42;
        bool sel = ((int)gs.activeWeapon == i);
        bool avail = (i == 0 || charges[i] > 0);
        fillRect(fb, bx, DOCK_Y0 + 2, 39, 22, sel ? makeRgb15(6, 20, 28) : panel);
        drawRectOutline(fb, bx, DOCK_Y0 + 2, 39, 22, sel ? gold : (avail ? cyan : makeRgb15(8, 8, 10)));
        drawText(fb, bx + 4, DOCK_Y0 + 6, labels[i], avail ? white : makeRgb15(10, 10, 12));
        if (i > 0) {
            char cbuf[4];
            snprintf(cbuf, sizeof(cbuf), "%d", charges[i]);
            drawText(fb, bx + 28, DOCK_Y0 + 14, cbuf, avail ? gold : makeRgb15(10, 10, 12));
        }
    }

    // Victory / Defeat Overlay Banner
    if (gs.phase == PHASE_VICTORY || gs.phase == PHASE_DEFEAT) {
        fillRect(fb, 28, 52, 200, 74, dark);
        drawRectOutline(fb, 28, 52, 200, 74, gs.phase == PHASE_VICTORY ? gold : red);
        drawText(fb, 70, 64, gs.phase == PHASE_VICTORY ? "STAGE VICTORY!" : "FLEET DEFEATED", gs.phase == PHASE_VICTORY ? gold : red);
        char sbuf[32];
        snprintf(sbuf, sizeof(sbuf), "SCORE: %d", gs.score);
        drawText(fb, 80, 82, sbuf, cyan);
        drawText(fb, 46, 104, gs.phase == PHASE_VICTORY ? "TAP / A: NEXT STAGE" : "TAP / A: RETRY STAGE", white);
    }
}
