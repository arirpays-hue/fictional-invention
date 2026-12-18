#include "game_engine.h"
#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const TheaterInfo THEATERS[] = {
    {"TROPICAL LAGOON",  BIOME_TROPICAL, WEATHER_CLEAR, (uint16_t)(RGB15(2, 16, 19) | BIT(15))},
    {"ARCTIC GLACIER",   BIOME_ARCTIC,   WEATHER_SNOW,  (uint16_t)(RGB15(4, 13, 21) | BIT(15))},
    {"MAGMA REEF",       BIOME_VOLCANIC, WEATHER_STORM, (uint16_t)(RGB15(10, 6, 8)  | BIT(15))},
    {"BIOLUM ABYSS",     BIOME_BIOLUM,   WEATHER_NIGHT, (uint16_t)(RGB15(2, 7, 15)  | BIT(15))},
    {"MEDITERRANEAN",    BIOME_TROPICAL, WEATHER_CLEAR, (uint16_t)(RGB15(3, 14, 22) | BIT(15))},
    {"NORTH ATLANTIC",   BIOME_ARCTIC,   WEATHER_STORM, (uint16_t)(RGB15(3, 9, 15)  | BIT(15))},
    {"BARRIER REEF",     BIOME_TROPICAL, WEATHER_CLEAR, (uint16_t)(RGB15(2, 19, 22) | BIT(15))},
    {"MARIANA TRENCH",   BIOME_BIOLUM,   WEATHER_NIGHT, (uint16_t)(RGB15(1, 5, 11)  | BIT(15))},
    {"SAKURA STRAIT",    BIOME_TROPICAL, WEATHER_CLEAR, (uint16_t)(RGB15(4, 12, 18) | BIT(15))},
    {"PIRATE COVE",      BIOME_TROPICAL, WEATHER_STORM, (uint16_t)(RGB15(3, 16, 18) | BIT(15))},
    {"SUNKEN ATLANTIS",  BIOME_BIOLUM,   WEATHER_CLEAR, (uint16_t)(RGB15(3, 14, 20) | BIT(15))},
    {"ICELAND MAGMA",    BIOME_VOLCANIC, WEATHER_SNOW,  (uint16_t)(RGB15(8, 6, 10)  | BIT(15))}
};

static int oceanChannel = -1;

const TheaterInfo& getTheaterInfo(int idx) {
    int n = (int)(sizeof(THEATERS) / sizeof(THEATERS[0]));
    return THEATERS[(idx % n + n) % n];
}

int getTheaterCount() {
    return (int)(sizeof(THEATERS) / sizeof(THEATERS[0]));
}

static uint32_t nextRng(GameState& gs) {
    uint32_t x = gs.rng ? gs.rng : 0x13579BDFu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    gs.rng = x;
    return x;
}

static int rngRange(GameState& gs, int bound) {
    return bound > 0 ? (int)(nextRng(gs) % (uint32_t)bound) : 0;
}

void playNdsSfx(const GameState& gs, const NdsSfx8& clip, uint8_t vol) {
    if (!gs.audioOn) return;
    soundPlaySample(clip.data, SoundFormat_8Bit, clip.size, clip.sampleRate, vol, 64, clip.loop != 0, 0);
}

void startOceanAmbience(const GameState& gs) {
    if (oceanChannel >= 0) {
        soundKill(oceanChannel);
        oceanChannel = -1;
    }
    if (!gs.audioOn) return;
    oceanChannel = soundPlaySample(
        sfx_ocean_loop.data, SoundFormat_8Bit, sfx_ocean_loop.size,
        sfx_ocean_loop.sampleRate, 44, 64, true, 0
    );
}

bool shipContains(const NavalShip& s, int c, int r) {
    if (s.horizontal) {
        return r == s.row && c >= s.col && c < (s.col + s.length);
    }
    return c == s.col && r >= s.row && r < (s.row + s.length);
}

bool isShipSunk(const NavalShip& s, const uint8_t board[MAX_GRID][MAX_GRID]) {
    for (int k = 0; k < s.length; k++) {
        int c = s.horizontal ? (s.col + k) : s.col;
        int r = s.horizontal ? s.row : (s.row + k);
        if (board[r][c] != 2) return false;
    }
    return true;
}

int countAliveShips(const NavalShip* ships, int count, const uint8_t board[MAX_GRID][MAX_GRID]) {
    int alive = 0;
    for (int i = 0; i < count; i++) {
        if (!isShipSunk(ships[i], board)) alive++;
    }
    return alive;
}

static void addVfx(GameState& gs, uint8_t kind, float gx, float gy) {
    for (int i = 0; i < MAX_VFX; i++) {
        if (!gs.vfx[i].active) {
            gs.vfx[i] = {1, kind, gx, gy, 0.0f};
            return;
        }
    }
    gs.vfx[0] = {1, kind, gx, gy, 0.0f};
}

static void spawnMissile(GameState& gs, float sx, float sy, int tc, int tr, bool isEnemy, bool isSalvo) {
    for (int i = 0; i < 8; i++) {
        if (!gs.missiles[i].active) {
            gs.missiles[i] = {
                1, (uint8_t)(isEnemy ? 1 : 0), (uint8_t)(isSalvo ? 1 : 0),
                (uint8_t)tc, (uint8_t)tr, sx, sy, 0.0f, isSalvo ? 0.048f : 0.042f
            };
            return;
        }
    }
}

static int gridSizeForStage(int stage) {
    if (stage <= 4)  return 7;
    if (stage <= 14) return 8;
    return 9;
}

struct ShipSpec { WarshipClass cls; uint8_t len; const char* name; };

static int getFleetSpecs(int stage, ShipSpec out[MAX_SHIPS]) {
    if (stage <= 4) {
        out[0] = {SHIP_DESTROYER, 4, "DESTROYER"};
        out[1] = {SHIP_SUBMARINE, 3, "SUBMARINE"};
        out[2] = {SHIP_CORVETTE,  2, "CORVETTE"};
        out[3] = {SHIP_CORVETTE,  2, "PATROL"};
        return 4;
    }
    if (stage <= 9) {
        out[0] = {SHIP_CARRIER,   4, "CARRIER"};
        out[1] = {SHIP_DESTROYER, 3, "DESTROYER"};
        out[2] = {SHIP_SUBMARINE, 3, "SUBMARINE"};
        out[3] = {SHIP_CORVETTE,  2, "CORVETTE"};
        out[4] = {SHIP_CORVETTE,  2, "PATROL"};
        return 5;
    }
    if (stage <= 14) {
        out[0] = {SHIP_CARRIER,   4, "CARRIER"};
        out[1] = {SHIP_DESTROYER, 3, "DESTROYER"};
        out[2] = {SHIP_SUBMARINE, 3, "SUBMARINE"};
        out[3] = {SHIP_CORVETTE,  2, "CORVETTE"};
        out[4] = {SHIP_GUNBOAT,   1, "GUNBOAT"};
        out[5] = {SHIP_GUNBOAT,   1, "INTERCEPT"};
        return 6;
    }
    out[0] = {SHIP_CARRIER,    5, "CARRIER"};
    out[1] = {SHIP_BATTLESHIP, 4, "BATTLESHIP"};
    out[2] = {SHIP_DESTROYER,  3, "DESTROYER"};
    out[3] = {SHIP_SUBMARINE,  3, "SUBMARINE"};
    out[4] = {SHIP_CORVETTE,   2, "CORVETTE"};
    out[5] = {SHIP_GUNBOAT,    1, "GUNBOAT"};
    out[6] = {SHIP_GUNBOAT,    1, "INTERCEPT"};
    return 7;
}

static void placeFleet(GameState& gs, NavalShip out[MAX_SHIPS], int& outCount) {
    ShipSpec specs[MAX_SHIPS];
    int count = getFleetSpecs(gs.stage, specs);
    int n = gs.gridSize;
    uint8_t occ[MAX_GRID][MAX_GRID];

    for (int restart = 0; restart < 24; restart++) {
        memset(occ, 0, sizeof(occ));
        bool allOk = true;
        for (int i = 0; i < count; i++) {
            bool placed = false;
            for (int att = 0; att < 140; att++) {
                uint8_t horiz = (uint8_t)(rngRange(gs, 2));
                int maxC = horiz ? (n - specs[i].len + 1) : n;
                int maxR = horiz ? n : (n - specs[i].len + 1);
                int c0 = rngRange(gs, maxC);
                int r0 = rngRange(gs, maxR);
                bool ok = true;
                for (int k = 0; k < specs[i].len && ok; k++) {
                    int c = horiz ? (c0 + k) : c0;
                    int r = horiz ? r0 : (r0 + k);
                    for (int dr = -1; dr <= 1 && ok; dr++) {
                        for (int dc = -1; dc <= 1; dc++) {
                            int nc = c + dc, nr = r + dr;
                            if (nc >= 0 && nc < n && nr >= 0 && nr < n && occ[nr][nc]) {
                                ok = false;
                                break;
                            }
                        }
                    }
                }
                if (ok) {
                    for (int k = 0; k < specs[i].len; k++) {
                        int c = horiz ? (c0 + k) : c0;
                        int r = horiz ? r0 : (r0 + k);
                        occ[r][c] = 1;
                    }
                    out[i].id = (uint8_t)i;
                    out[i].cls = specs[i].cls;
                    out[i].length = specs[i].len;
                    out[i].horizontal = horiz;
                    out[i].col = (uint8_t)c0;
                    out[i].row = (uint8_t)r0;
                    out[i].sunk = 0;
                    strncpy(out[i].name, specs[i].name, 13);
                    out[i].name[13] = '\0';
                    placed = true;
                    break;
                }
            }
            if (!placed) { allOk = false; break; }
        }
        if (allOk) { outCount = count; return; }
    }
    // Deterministic fallback
    for (int i = 0; i < count; i++) {
        out[i] = {(uint8_t)i, specs[i].cls, specs[i].len, 1, 0, (uint8_t)(i % n), 0, ""};
        strncpy(out[i].name, specs[i].name, 13);
        out[i].name[13] = '\0';
    }
    outCount = count;
}

static void placeFeatures(GameState& gs) {
    gs.featureCount = 0;
    int n = gs.gridSize;
    int mines  = (gs.stage >= 3 || gs.sandboxArsenal) ? 2 : 1;
    int crates = 1;
    for (int m = 0; m < mines + crates && gs.featureCount < MAX_FEATS; m++) {
        for (int att = 0; att < 80; att++) {
            int c = rngRange(gs, n);
            int r = rngRange(gs, n);
            bool used = false;
            for (int i = 0; i < gs.enemyShipCount; i++) {
                if (shipContains(gs.enemyShips[i], c, r)) { used = true; break; }
            }
            for (int i = 0; i < gs.featureCount; i++) {
                if (gs.features[i].col == c && gs.features[i].row == r) { used = true; break; }
            }
            if (!used) {
                uint8_t kind = (m < mines) ? 0 : 1;
                gs.features[gs.featureCount++] = {
                    (uint8_t)c, (uint8_t)r, kind, 0, (uint8_t)(kind == 1 ? 1 : 0),
                    (int8_t)(kind == 1 ? 9 : 99)
                };
                break;
            }
        }
    }
}

void initGame(GameState& gs, int stage, uint32_t seed) {
    int prevBest = gs.bestScore;
    uint8_t prevAudio = gs.audioOn;
    uint8_t prevSandbox = gs.sandboxArsenal;
    memset(&gs, 0, sizeof(GameState));
    gs.bestScore = prevBest;
    gs.audioOn = prevAudio;
    gs.sandboxArsenal = prevSandbox;
    gs.stage = stage < 1 ? 1 : stage;
    gs.gridSize = gridSizeForStage(gs.stage);
    gs.theaterIdx = (gs.stage - 1) % getTheaterCount();
    gs.rng = seed ? seed : (0x9E3779B9u ^ (uint32_t)(stage * 7919));
    gs.phase = PHASE_PLAYING;
    gs.playerTurn = 1;
    gs.cursorC = (uint8_t)(gs.gridSize / 2);
    gs.cursorR = (uint8_t)(gs.gridSize / 2);
    gs.activeWeapon = WPN_CANNON;

    placeFleet(gs, gs.enemyShips, gs.enemyShipCount);
    placeFleet(gs, gs.playerShips, gs.playerShipCount);
    placeFeatures(gs);

    if (gs.sandboxArsenal) {
        gs.sonarCharges = 2; gs.torpedoCharges = 2; gs.salvoCharges = 2;
        gs.jetsCharges = 2;  gs.satCharges = 2;
    } else {
        gs.sonarCharges   = 1;
        gs.torpedoCharges = 1;
        gs.salvoCharges   = (gs.stage >= 3) ? 1 : 0;
        gs.jetsCharges    = (gs.stage >= 5) ? 1 : 0;
        gs.satCharges     = (gs.stage >= 7) ? 1 : 0;
    }

    // Spawn ambient marine wildlife
    for (int i = 0; i < 6; i++) {
        gs.critters[i].x = 20.0f + (float)rngRange(gs, 210);
        gs.critters[i].y = 18.0f + (float)rngRange(gs, 130);
        float dir = (i % 2 == 0) ? 1.0f : -1.0f;
        gs.critters[i].vx = dir * (0.16f + (i % 3) * 0.08f);
        gs.critters[i].vy = ((i % 3) - 1) * 0.05f;
        gs.critters[i].kind = (uint8_t)(i % 4);
    }

    snprintf(gs.statusMsg, sizeof(gs.statusMsg), "STAGE %d: ENGAGE ENEMY FLEET!", gs.stage);
    snprintf(gs.radioMsg, sizeof(gs.radioMsg), "CIC: ALL WEAPONS HOT.");
    startOceanAmbience(gs);
}

static bool hasUnresolvedPlayerProjectiles(const GameState& gs) {
    for (int i = 0; i < 8; i++) if (gs.missiles[i].active) return true;
    if (gs.torpedo.active || gs.jets.active) return true;
    return false;
}

static void triggerEnemyCounterStrike(GameState& gs);

static void resolvePlayerHitCell(GameState& gs, int c, int r, bool& anyHit, bool& anyMine, bool& anyCrate, int& sunkIdx) {
    int n = gs.gridSize;
    if (c < 0 || c >= n || r < 0 || r >= n) return;

    // Check sea features
    for (int i = 0; i < gs.featureCount; i++) {
        SeaFeature& f = gs.features[i];
        if (!f.triggered && f.col == c && f.row == r) {
            f.triggered = 1;
            if (f.kind == 0) {
                anyMine = true;
                addVfx(gs, 0, c + 0.5f, r + 0.5f);
                for (int dr = -1; dr <= 1; dr++) {
                    for (int dc = -1; dc <= 1; dc++) {
                        if (dc == 0 && dr == 0) continue;
                        int nc = c + dc, nr = r + dr;
                        if (nc >= 0 && nc < n && nr >= 0 && nr < n && gs.enemyFog[nr][nc] != 2) {
                            bool dummyH = false, dummyM = false, dummyC = false;
                            int dummyS = -1;
                            resolvePlayerHitCell(gs, nc, nr, dummyH, dummyM, dummyC, dummyS);
                            if (dummyH) anyHit = true;
                            if (dummyS >= 0) sunkIdx = dummyS;
                        }
                    }
                }
            } else {
                anyCrate = true;
                gs.score += 300;
                // Repair one damaged player hull cell or grant weapon
                bool repaired = false;
                for (int si = 0; si < gs.playerShipCount && !repaired; si++) {
                    if (isShipSunk(gs.playerShips[si], gs.playerHits)) continue;
                    for (int k = 0; k < gs.playerShips[si].length; k++) {
                        int pc = gs.playerShips[si].horizontal ? (gs.playerShips[si].col + k) : gs.playerShips[si].col;
                        int pr = gs.playerShips[si].horizontal ? gs.playerShips[si].row : (gs.playerShips[si].row + k);
                        if (gs.playerHits[pr][pc] == 2) {
                            gs.playerHits[pr][pc] = 0;
                            repaired = true;
                            break;
                        }
                    }
                }
                if (repaired) {
                    snprintf(gs.radioMsg, sizeof(gs.radioMsg), "CRATE: +1 HULL REPAIRED!");
                } else {
                    gs.salvoCharges = (gs.salvoCharges < 2) ? gs.salvoCharges + 1 : 2;
                    snprintf(gs.radioMsg, sizeof(gs.radioMsg), "CRATE: +1 SALVO ARMED!");
                }
            }
        }
    }

    int hitShip = -1;
    for (int i = 0; i < gs.enemyShipCount; i++) {
        if (shipContains(gs.enemyShips[i], c, r)) { hitShip = i; break; }
    }

    if (hitShip >= 0) {
        if (gs.enemyFog[r][c] != 2) gs.totalHits++;
        gs.enemyFog[r][c] = 2;
        anyHit = true;
        addVfx(gs, 0, c + 0.5f, r + 0.5f);
        gs.shakeFrames = 10;
        gs.flashFrames = 6;
        bool sunkNow = isShipSunk(gs.enemyShips[hitShip], gs.enemyFog);
        if (sunkNow) {
            gs.enemyShips[hitShip].sunk = 1;
            sunkIdx = hitShip;
        }
        int mult = 1 + (gs.hitStreak < 3 ? gs.hitStreak : 3);
        gs.score += (sunkNow ? 250 : 100) * mult;
    } else {
        if (gs.enemyFog[r][c] != 2) gs.enemyFog[r][c] = 1;
        addVfx(gs, 1, c + 0.5f, r + 0.5f);
    }
}

static void finishPlayerAction(GameState& gs, bool anyHit, bool anyMine, bool anyCrate, int sunkIdx, bool fromSpecial) {
    // Tick supply crates
    for (int i = 0; i < gs.featureCount; i++) {
        if (!gs.features[i].triggered && gs.features[i].kind == 1) {
            if (--gs.features[i].turnsLeft <= 0) gs.features[i].triggered = 1;
        }
    }

    if (countAliveShips(gs.enemyShips, gs.enemyShipCount, gs.enemyFog) == 0) {
        gs.score += 300 + gs.stage * 40;
        if (gs.score > gs.bestScore) gs.bestScore = gs.score;
        gs.phase = PHASE_VICTORY;
        playNdsSfx(gs, sfx_victory, 120);
        snprintf(gs.statusMsg, sizeof(gs.statusMsg), "VICTORY! ENEMY FLEET DESTROYED!");
        snprintf(gs.radioMsg, sizeof(gs.radioMsg), "COMMAND: SECTOR SECURED!");
        return;
    }

    if (anyHit || anyMine) {
        gs.hitStreak++;
        gs.turnHits++;
        playNdsSfx(gs, (sunkIdx >= 0 || anyMine) ? sfx_sink : sfx_hit, 118);
        if (sunkIdx >= 0) {
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "SUNK ENEMY %s!", gs.enemyShips[sunkIdx].name);
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "WEAPONS: TARGET GOING UNDER!");
            if (gs.torpedoCharges < 2) gs.torpedoCharges++;
        } else if (anyMine) {
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "MINE BLAST 3X3! ENEMY ALERT!");
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "BRIDGE: BRACE FOR RETURN FIRE!");
        } else {
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "DIRECT HIT! STREAK X%d", gs.hitStreak);
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "WEAPONS: SOLID HULL IMPACT!");
        }

        if (gs.hitStreak == 3 && gs.sonarCharges < 2) gs.sonarCharges++;
        if (gs.hitStreak == 4 && gs.salvoCharges < 2) gs.salvoCharges++;
        if (gs.hitStreak == 5 && gs.jetsCharges < 2)  gs.jetsCharges++;
        if (gs.hitStreak == 6 && gs.satCharges < 2)   gs.satCharges++;

        if (anyMine || fromSpecial || gs.turnHits >= 2) {
            gs.turnHits = 0;
            gs.playerTurn = 0;
            gs.enemyDelayFrames = 32;
        } else {
            gs.playerTurn = 1;
        }
    } else if (anyCrate) {
        playNdsSfx(gs, sfx_sonar, 100);
        gs.turnHits = 0;
        gs.playerTurn = 0;
        gs.enemyDelayFrames = 28;
    } else {
        gs.hitStreak = 0;
        gs.turnHits = 0;
        playNdsSfx(gs, sfx_splash, 95);
        snprintf(gs.statusMsg, sizeof(gs.statusMsg), "SPLASH! ENEMY RETURNING FIRE...");
        snprintf(gs.radioMsg, sizeof(gs.radioMsg), "SPOTTER: OPEN WATER, SHIFTING.");
        gs.playerTurn = 0;
        gs.enemyDelayFrames = 30;
    }
}

// 100% Fair Bayesian Probability Heatmap Enemy AI (zero peeking at hidden player ships!)
static void pickBayesianTarget(GameState& gs, int& outC, int& outR, const uint8_t picked[MAX_GRID][MAX_GRID]) {
    int n = gs.gridSize;
    uint8_t forbidden[MAX_GRID][MAX_GRID];
    int heat[MAX_GRID][MAX_GRID];
    memset(forbidden, 0, sizeof(forbidden));
    memset(heat, 0, sizeof(heat));

    for (int r = 0; r < n; r++) {
        for (int c = 0; c < n; c++) {
            if (gs.playerHits[r][c] == 1) forbidden[r][c] = 1;
        }
    }
    // 8-way exclusion halo around already sunk ships
    int remLens[MAX_SHIPS];
    int remCount = 0;
    for (int i = 0; i < gs.playerShipCount; i++) {
        if (isShipSunk(gs.playerShips[i], gs.playerHits)) {
            for (int k = 0; k < gs.playerShips[i].length; k++) {
                int sc = gs.playerShips[i].horizontal ? (gs.playerShips[i].col + k) : gs.playerShips[i].col;
                int sr = gs.playerShips[i].horizontal ? gs.playerShips[i].row : (gs.playerShips[i].row + k);
                for (int dr = -1; dr <= 1; dr++) {
                    for (int dc = -1; dc <= 1; dc++) {
                        int nc = sc + dc, nr = sr + dr;
                        if (nc >= 0 && nc < n && nr >= 0 && nr < n) forbidden[nr][nc] = 1;
                    }
                }
            }
        } else {
            remLens[remCount++] = gs.playerShips[i].length;
        }
    }
    if (remCount == 0) { remLens[0] = 1; remCount = 1; }

    auto canTarget = [&](int c, int r) -> bool {
        if (c < 0 || c >= n || r < 0 || r >= n) return false;
        uint8_t st = gs.playerHits[r][c];
        return (st == 0 || st == 3) && !picked[r][c];
    };

    for (int li = 0; li < remCount; li++) {
        int len = remLens[li];
        // Horizontal legal placements
        for (int r = 0; r < n; r++) {
            for (int c0 = 0; c0 <= n - len; c0++) {
                bool valid = true;
                int hits = 0;
                for (int k = 0; k < len; k++) {
                    if (forbidden[r][c0 + k]) { valid = false; break; }
                    if (gs.playerHits[r][c0 + k] == 2) hits++;
                }
                if (valid) {
                    int w = 1 + hits * 22;
                    for (int k = 0; k < len; k++) {
                        if (canTarget(c0 + k, r)) heat[r][c0 + k] += w;
                    }
                }
            }
        }
        if (len <= 1) continue;
        // Vertical legal placements
        for (int c = 0; c < n; c++) {
            for (int r0 = 0; r0 <= n - len; r0++) {
                bool valid = true;
                int hits = 0;
                for (int k = 0; k < len; k++) {
                    if (forbidden[r0 + k][c]) { valid = false; break; }
                    if (gs.playerHits[r0 + k][c] == 2) hits++;
                }
                if (valid) {
                    int w = 1 + hits * 22;
                    for (int k = 0; k < len; k++) {
                        if (canTarget(c, r0 + k)) heat[r0 + k][c] += w;
                    }
                }
            }
        }
    }

    int bestScore = -1;
    outC = -1; outR = -1;
    for (int r = 0; r < n; r++) {
        for (int c = 0; c < n; c++) {
            if (!canTarget(c, r)) continue;
            int sc = forbidden[r][c] ? 0 : (heat[r][c] + (((c + r) & 1) == 0 ? 2 : 0));
            if (sc > bestScore || (sc == bestScore && rngRange(gs, 3) == 0)) {
                bestScore = sc;
                outC = c;
                outR = r;
            }
        }
    }
}

static void triggerEnemyCounterStrike(GameState& gs) {
    gs.enemyTurnNum++;
    int shots = 1;
    if (gs.stage >= 10 && (gs.enemyTurnNum % 5 == 0)) shots = 3;
    else if (gs.stage >= 3 && (gs.enemyTurnNum % 3 == 0)) shots = 2;

    uint8_t picked[MAX_GRID][MAX_GRID];
    memset(picked, 0, sizeof(picked));
    bool launchedAny = false;
    for (int s = 0; s < shots; s++) {
        int tc = -1, tr = -1;
        pickBayesianTarget(gs, tc, tr, picked);
        if (tc >= 0 && tr >= 0) {
            picked[tr][tc] = 1;
            spawnMissile(gs, (float)gs.gridSize * (0.3f + s * 0.2f), -0.5f, tc, tr, true, shots > 1);
            launchedAny = true;
        }
    }
    if (launchedAny) {
        playNdsSfx(gs, shots > 1 ? sfx_alert : sfx_launch, 105);
        snprintf(gs.statusMsg, sizeof(gs.statusMsg), shots > 1 ? "INCOMING %d-SHELL ENEMY BARRAGE!" : "ENEMY ARTILLERY INBOUND!", shots);
    } else {
        gs.playerTurn = 1;
    }
}

static void resolveEnemyImpactCell(GameState& gs, int c, int r) {
    int n = gs.gridSize;
    if (c < 0 || c >= n || r < 0 || r >= n) return;
    int hitIdx = -1;
    for (int i = 0; i < gs.playerShipCount; i++) {
        if (shipContains(gs.playerShips[i], c, r)) { hitIdx = i; break; }
    }
    if (hitIdx >= 0) {
        gs.playerHits[r][c] = 2;
        bool sunk = isShipSunk(gs.playerShips[hitIdx], gs.playerHits);
        if (sunk) gs.playerShips[hitIdx].sunk = 1;
        if (gs.showPlayerBoard) addVfx(gs, 0, c + 0.5f, r + 0.5f);
        gs.shakeFrames = 12;
        playNdsSfx(gs, sunk ? sfx_sink : sfx_hit, 118);
        if (sunk) {
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "ALERT! YOUR %s SUNK!", gs.playerShips[hitIdx].name);
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "MAYDAY! ABANDON SHIP!");
        } else {
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "YOUR FLEET HIT AT %c%d!", 'A' + c, r + 1);
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "DAMAGE CTRL: SEAL BULKHEADS!");
        }
        if (countAliveShips(gs.playerShips, gs.playerShipCount, gs.playerHits) == 0) {
            gs.phase = PHASE_DEFEAT;
            playNdsSfx(gs, sfx_defeat, 120);
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "DEFEAT! ALL SHIPS LOST.");
        }
    } else {
        if (gs.playerHits[r][c] == 0) gs.playerHits[r][c] = 1;
        if (gs.showPlayerBoard) addVfx(gs, 1, c + 0.5f, r + 0.5f);
        playNdsSfx(gs, sfx_splash, 85);
        snprintf(gs.statusMsg, sizeof(gs.statusMsg), "ENEMY MISSED AT %c%d! YOUR TURN.", 'A' + c, r + 1);
    }
}

void fireAtCell(GameState& gs, int col, int row) {
    if (gs.phase != PHASE_PLAYING || !gs.playerTurn) return;
    if (gs.showPlayerBoard) {
        rotatePlayerShipAt(gs, col, row);
        return;
    }
    if (hasUnresolvedPlayerProjectiles(gs)) return;
    int n = gs.gridSize;
    if (col < 0 || col >= n || row < 0 || row >= n) return;

    gs.cursorC = (uint8_t)col;
    gs.cursorR = (uint8_t)row;

    switch (gs.activeWeapon) {
        case WPN_SONAR: {
            if (gs.sonarCharges <= 0) { gs.activeWeapon = WPN_CANNON; return; }
            gs.sonarCharges--;
            gs.activeWeapon = WPN_CANNON;
            addVfx(gs, 2, col + 0.5f, row + 0.5f);
            playNdsSfx(gs, sfx_sonar, 115);
            int found = 0;
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    int nc = col + dc, nr = row + dr;
                    if (nc < 0 || nc >= n || nr < 0 || nr >= n) continue;
                    for (int fi = 0; fi < gs.featureCount; fi++) {
                        if (gs.features[fi].col == nc && gs.features[fi].row == nr) gs.features[fi].revealed = 1;
                    }
                    if (gs.enemyFog[nr][nc] == 0) {
                        bool hasShip = false;
                        for (int si = 0; si < gs.enemyShipCount; si++) {
                            if (shipContains(gs.enemyShips[si], nc, nr)) { hasShip = true; break; }
                        }
                        if (hasShip) { gs.enemyFog[nr][nc] = 3; found++; }
                        else gs.enemyFog[nr][nc] = 1;
                    }
                }
            }
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "SONAR PING: %d CONTACTS FOUND!", found);
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "SONAR: METALLIC ECHOES LOCKED.");
            return;
        }
        case WPN_SATELLITE: {
            if (gs.satCharges <= 0) { gs.activeWeapon = WPN_CANNON; return; }
            gs.satCharges--;
            gs.activeWeapon = WPN_CANNON;
            addVfx(gs, 3, (float)n * 0.5f, (float)n * 0.5f);
            playNdsSfx(gs, sfx_sonar, 115);
            int revealed = 0;
            for (int si = 0; si < gs.enemyShipCount && revealed < 3; si++) {
                if (isShipSunk(gs.enemyShips[si], gs.enemyFog)) continue;
                for (int k = 0; k < gs.enemyShips[si].length && revealed < 3; k++) {
                    int sc = gs.enemyShips[si].horizontal ? (gs.enemyShips[si].col + k) : gs.enemyShips[si].col;
                    int sr = gs.enemyShips[si].horizontal ? gs.enemyShips[si].row : (gs.enemyShips[si].row + k);
                    if (gs.enemyFog[sr][sc] == 0) {
                        gs.enemyFog[sr][sc] = 3;
                        revealed++;
                        break;
                    }
                }
            }
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "SPY SAT: %d HULL SIGNATURES!", revealed);
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "ORBITAL: THERMAL TRACK ONLINE.");
            return;
        }
        case WPN_TORPEDO: {
            if (gs.torpedoCharges <= 0) { gs.activeWeapon = WPN_CANNON; return; }
            gs.torpedoCharges--;
            gs.activeWeapon = WPN_CANNON;
            gs.shotsFired++;
            int stopR = 0;
            bool hit = false;
            for (int r = n - 1; r >= 0; r--) {
                if (gs.enemyFog[r][col] == 2) continue;
                for (int si = 0; si < gs.enemyShipCount; si++) {
                    if (shipContains(gs.enemyShips[si], col, r)) { stopR = r; hit = true; break; }
                }
                if (hit) break;
            }
            gs.torpedo = {1, 0, (uint8_t)col, (uint8_t)stopR, (uint8_t)(hit ? 1 : 0), (float)n + 0.2f};
            playNdsSfx(gs, sfx_torpedo, 115);
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "TORPEDO RUNNING IN LANE %c!", 'A' + col);
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "TUBE 1: FISH IN THE WATER!");
            return;
        }
        case WPN_SALVO: {
            if (gs.salvoCharges <= 0) { gs.activeWeapon = WPN_CANNON; return; }
            gs.salvoCharges--;
            gs.activeWeapon = WPN_CANNON;
            const int dcs[5] = {0, -1, 1, 0, 0};
            const int drs[5] = {0, 0, 0, -1, 1};
            int cnt = 0;
            for (int i = 0; i < 5; i++) {
                int nc = col + dcs[i], nr = row + drs[i];
                if (nc >= 0 && nc < n && nr >= 0 && nr < n && gs.enemyFog[nr][nc] != 2 && gs.enemyFog[nr][nc] != 1) {
                    spawnMissile(gs, (float)n * (0.2f + i * 0.15f), (float)n + 0.5f, nc, nr, false, true);
                    gs.shotsFired++;
                    cnt++;
                }
            }
            if (cnt > 0) {
                playNdsSfx(gs, sfx_launch, 115);
                snprintf(gs.statusMsg, sizeof(gs.statusMsg), "5-ROCKET SALVO AWAY!");
                snprintf(gs.radioMsg, sizeof(gs.radioMsg), "WEAPONS: FULL BARRAGE OUT!");
            }
            return;
        }
        case WPN_JETS: {
            if (gs.jetsCharges <= 0) { gs.activeWeapon = WPN_CANNON; return; }
            gs.jetsCharges--;
            gs.activeWeapon = WPN_CANNON;
            gs.jets = {1, 0, (uint8_t)row, {0,0,0,0}, 0, 0, 0.0f};
            for (int c = 0; c < n && gs.jets.colCount < 4; c++) {
                if (gs.enemyFog[row][c] == 0 || gs.enemyFog[row][c] == 3) {
                    gs.jets.cols[gs.jets.colCount++] = (uint8_t)c;
                    gs.shotsFired++;
                }
            }
            if (gs.jets.colCount == 0) {
                gs.jets.active = 0;
                return;
            }
            playNdsSfx(gs, sfx_jet, 118);
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "TWIN JETS BOMBING ROW %d!", row + 1);
            snprintf(gs.radioMsg, sizeof(gs.radioMsg), "VIPER FLIGHT: BOMBS AWAY!");
            return;
        }
        default: {
            if (gs.enemyFog[row][col] == 1 || gs.enemyFog[row][col] == 2) return;
            gs.shotsFired++;
            spawnMissile(gs, (float)n * 0.5f, (float)n + 0.5f, col, row, false, false);
            playNdsSfx(gs, sfx_launch, 108);
            snprintf(gs.statusMsg, sizeof(gs.statusMsg), "MISSILE AWAY -> %c%d", 'A' + col, row + 1);
            return;
        }
    }
}

void cycleWeapon(GameState& gs, int dir) {
    int w = (int)gs.activeWeapon;
    for (int step = 0; step < 6; step++) {
        w = (w + dir + 6) % 6;
        if (w == WPN_CANNON ||
            (w == WPN_SONAR     && gs.sonarCharges > 0) ||
            (w == WPN_TORPEDO   && gs.torpedoCharges > 0) ||
            (w == WPN_SALVO     && gs.salvoCharges > 0) ||
            (w == WPN_JETS      && gs.jetsCharges > 0) ||
            (w == WPN_SATELLITE && gs.satCharges > 0)) {
            gs.activeWeapon = (WeaponKind)w;
            return;
        }
    }
    gs.activeWeapon = WPN_CANNON;
}

void toggleFleetView(GameState& gs) {
    gs.showPlayerBoard = gs.showPlayerBoard ? 0 : 1;
}

void rotatePlayerShipAt(GameState& gs, int col, int row) {
    if (gs.shotsFired > 0) return; // Allow ship rotation before opening fire
    int idx = -1;
    for (int i = 0; i < gs.playerShipCount; i++) {
        if (shipContains(gs.playerShips[i], col, row)) { idx = i; break; }
    }
    if (idx < 0 || gs.playerShips[idx].length <= 1) return;

    NavalShip cand = gs.playerShips[idx];
    cand.horizontal = cand.horizontal ? 0 : 1;
    int n = gs.gridSize;
    if (cand.horizontal && cand.col + cand.length > n) cand.col = (uint8_t)(n - cand.length);
    if (!cand.horizontal && cand.row + cand.length > n) cand.row = (uint8_t)(n - cand.length);

    for (int k = 0; k < cand.length; k++) {
        int c = cand.horizontal ? (cand.col + k) : cand.col;
        int r = cand.horizontal ? cand.row : (cand.row + k);
        for (int i = 0; i < gs.playerShipCount; i++) {
            if (i == idx) continue;
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    if (shipContains(gs.playerShips[i], c + dc, r + dr)) return;
                }
            }
        }
    }
    gs.playerShips[idx] = cand;
    snprintf(gs.statusMsg, sizeof(gs.statusMsg), "ROTATED %s!", cand.name);
}

void updateGameFrame(GameState& gs) {
    gs.frame++;
    if (gs.shakeFrames > 0) gs.shakeFrames--;
    if (gs.flashFrames > 0) gs.flashFrames--;

    // Ambient wildlife cruising
    for (int i = 0; i < 6; i++) {
        AmbientCritter& cr = gs.critters[i];
        cr.x += cr.vx;
        cr.y += cr.vy;
        if (cr.x < 10.0f)  { cr.x = 10.0f;  cr.vx = -cr.vx; }
        if (cr.x > 246.0f) { cr.x = 246.0f; cr.vx = -cr.vx; }
        if (cr.y < 14.0f)  { cr.y = 14.0f;  cr.vy = -cr.vy; }
        if (cr.y > 154.0f) { cr.y = 154.0f; cr.vy = -cr.vy; }
    }

    // Occasional ambient wildlife audio
    if (gs.phase == PHASE_PLAYING && (gs.frame % 480 == 240)) {
        playNdsSfx(gs, ((gs.frame / 480) & 1) ? sfx_seagull : sfx_whale, 55);
    }

    // Update VFX lifetimes
    for (int i = 0; i < MAX_VFX; i++) {
        if (gs.vfx[i].active) {
            gs.vfx[i].progress += (gs.vfx[i].kind >= 2) ? 0.025f : 0.045f;
            if (gs.vfx[i].progress >= 1.0f) gs.vfx[i].active = 0;
        }
    }

    if (gs.phase != PHASE_PLAYING) return;

    // Step ballistic missiles
    bool playerSalvoDone = false;
    bool pAnyHit = false, pAnyMine = false, pAnyCrate = false, pFromSpecial = false;
    int pSunkIdx = -1;
    bool enemyImpactOccurred = false;

    for (int i = 0; i < 8; i++) {
        ActiveMissile& m = gs.missiles[i];
        if (!m.active) continue;
        m.progress += m.speed;
        if (m.progress >= 1.0f) {
            m.active = 0;
            if (m.isEnemy) {
                resolveEnemyImpactCell(gs, m.targetC, m.targetR);
                enemyImpactOccurred = true;
            } else {
                resolvePlayerHitCell(gs, m.targetC, m.targetR, pAnyHit, pAnyMine, pAnyCrate, pSunkIdx);
                if (m.isSalvo) pFromSpecial = true;
                playerSalvoDone = true;
            }
        }
    }

    // Wait until last missile in a salvo lands before ending turn
    if (playerSalvoDone) {
        bool anyPlayerLeft = false;
        for (int i = 0; i < 8; i++) if (gs.missiles[i].active && !gs.missiles[i].isEnemy) anyPlayerLeft = true;
        if (!anyPlayerLeft) {
            finishPlayerAction(gs, pAnyHit, pAnyMine, pAnyCrate, pSunkIdx, pFromSpecial);
        }
    }

    if (enemyImpactOccurred) {
        bool anyEnemyLeft = false;
        for (int i = 0; i < 8; i++) if (gs.missiles[i].active && gs.missiles[i].isEnemy) anyEnemyLeft = true;
        if (!anyEnemyLeft && gs.phase == PHASE_PLAYING) {
            gs.playerTurn = 1;
        }
    }

    // Step Underwater Torpedo
    if (gs.torpedo.active) {
        gs.torpedo.curRow -= 0.14f;
        int curR = (int)gs.torpedo.curRow;
        if (curR >= 0 && curR < gs.gridSize && gs.enemyFog[curR][gs.torpedo.col] == 0) {
            if (!gs.torpedo.hitTarget || curR > gs.torpedo.stopRow) {
                gs.enemyFog[curR][gs.torpedo.col] = 1;
            }
        }
        if (gs.torpedo.curRow <= (float)gs.torpedo.stopRow) {
            gs.torpedo.active = 0;
            bool ah = false, am = false, ac = false;
            int si = -1;
            resolvePlayerHitCell(gs, gs.torpedo.col, gs.torpedo.stopRow, ah, am, ac, si);
            finishPlayerAction(gs, ah, am, ac, si, true);
        }
    }

    // Step Fighter Jet Squadron Airstrike
    if (gs.jets.active) {
        gs.jets.progress += 0.024f;
        float jetCol = gs.jets.progress * (float)(gs.gridSize + 2) - 1.0f;
        while (gs.jets.nextIdx < gs.jets.colCount && jetCol >= (float)gs.jets.cols[gs.jets.nextIdx]) {
            int dropC = gs.jets.cols[gs.jets.nextIdx++];
            bool ah = false, am = false, ac = false;
            int si = -1;
            resolvePlayerHitCell(gs, dropC, gs.jets.row, ah, am, ac, si);
            if (ah) playNdsSfx(gs, si >= 0 ? sfx_sink : sfx_hit, 110);
        }
        if (gs.jets.progress >= 1.0f) {
            gs.jets.active = 0;
            finishPlayerAction(gs, false, false, false, -1, true);
        }
    }

    // Enemy turn countdown
    if (!gs.playerTurn && gs.enemyDelayFrames > 0) {
        if (--gs.enemyDelayFrames == 0) {
            triggerEnemyCounterStrike(gs);
        }
    }
}
