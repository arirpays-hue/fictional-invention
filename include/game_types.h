#ifndef GAME_TYPES_H
#define GAME_TYPES_H

#include <stdint.h>

static constexpr int MAX_GRID   = 9;
static constexpr int MAX_SHIPS  = 8;
static constexpr int MAX_FEATS  = 8;
static constexpr int MAX_VFX    = 24;

enum WarshipClass : uint8_t {
    SHIP_CARRIER    = 0,
    SHIP_BATTLESHIP = 1,
    SHIP_DESTROYER  = 2,
    SHIP_SUBMARINE  = 3,
    SHIP_CORVETTE   = 4,
    SHIP_GUNBOAT    = 5
};

enum WeaponKind : uint8_t {
    WPN_CANNON    = 0,
    WPN_SONAR     = 1,
    WPN_TORPEDO   = 2,
    WPN_SALVO     = 3,
    WPN_JETS      = 4,
    WPN_SATELLITE = 5
};

enum BiomeTheme : uint8_t {
    BIOME_TROPICAL = 0,
    BIOME_ARCTIC   = 1,
    BIOME_VOLCANIC = 2,
    BIOME_BIOLUM   = 3
};

enum WeatherKind : uint8_t {
    WEATHER_CLEAR = 0,
    WEATHER_STORM = 1,
    WEATHER_SNOW  = 2,
    WEATHER_NIGHT = 3
};

enum GamePhase : uint8_t {
    PHASE_TITLE   = 0,
    PHASE_PLAYING = 1,
    PHASE_VICTORY = 2,
    PHASE_DEFEAT  = 3
};

struct NavalShip {
    uint8_t id;
    WarshipClass cls;
    uint8_t length;
    uint8_t horizontal;
    uint8_t col;
    uint8_t row;
    uint8_t sunk;
    char name[14];
};

struct SeaFeature {
    uint8_t col;
    uint8_t row;
    uint8_t kind;     // 0 = Sea Mine (3x3), 1 = Supply Crate
    uint8_t triggered;
    uint8_t revealed;
    int8_t  turnsLeft;
};

struct ActiveMissile {
    uint8_t active;
    uint8_t isEnemy;
    uint8_t isSalvo;
    uint8_t targetC;
    uint8_t targetR;
    float   startX;
    float   startY;
    float   progress;
    float   speed;
};

struct ActiveTorpedo {
    uint8_t active;
    uint8_t isEnemy;
    uint8_t col;
    uint8_t stopRow;
    uint8_t hitTarget;
    float   curRow;
};

struct ActiveJetRun {
    uint8_t active;
    uint8_t isEnemy;
    uint8_t row;
    uint8_t cols[4];
    uint8_t colCount;
    uint8_t nextIdx;
    float   progress;
};

struct ActiveVfx {
    uint8_t active;
    uint8_t kind; // 0 = Explosion, 1 = Splash, 2 = Sonar Ring, 3 = Sat Beam
    float   gx;
    float   gy;
    float   progress;
};

struct AmbientCritter {
    float   x;
    float   y;
    float   vx;
    float   vy;
    uint8_t kind; // 0 = Whale, 1 = Shark, 2 = Dolphin, 3 = Seagull
};

struct TheaterInfo {
    const char* name;
    BiomeTheme  biome;
    WeatherKind weather;
    uint16_t    tintRgb15;
};

struct GameState {
    GamePhase phase;
    int stage;
    int gridSize;
    int theaterIdx;
    uint32_t rng;
    uint32_t frame;

    uint8_t showPlayerBoard;
    uint8_t playerTurn;
    uint8_t sandboxArsenal;
    uint8_t audioOn;
    uint8_t cursorC;
    uint8_t cursorR;
    WeaponKind activeWeapon;

    // 0 = Unknown, 1 = Miss, 2 = Hit, 3 = Sonar/Sat Reveal
    uint8_t enemyFog[MAX_GRID][MAX_GRID];
    uint8_t playerHits[MAX_GRID][MAX_GRID];

    NavalShip enemyShips[MAX_SHIPS];
    int enemyShipCount;
    NavalShip playerShips[MAX_SHIPS];
    int playerShipCount;

    SeaFeature features[MAX_FEATS];
    int featureCount;

    int sonarCharges;
    int torpedoCharges;
    int salvoCharges;
    int jetsCharges;
    int satCharges;

    int hitStreak;
    int turnHits;
    int enemyTurnNum;
    int shotsFired;
    int totalHits;
    int score;
    int bestScore;

    int enemyDelayFrames;
    int returnBoardFrames;
    int shakeFrames;
    int flashFrames;

    ActiveMissile missiles[8];
    ActiveTorpedo torpedo;
    ActiveJetRun  jets;
    ActiveVfx     vfx[MAX_VFX];
    AmbientCritter critters[6];

    char statusMsg[44];
    char radioMsg[44];
};

#endif /* GAME_TYPES_H */
