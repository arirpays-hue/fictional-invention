#ifndef ASSETS_GFX_H
#define ASSETS_GFX_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t width;
    uint16_t height;
    const uint16_t* pixels; /* RGB15 | BIT(15) opaque, 0x0000 transparent */
} NdsSprite16;

extern const NdsSprite16 spr_p_carrier;
extern const NdsSprite16 spr_p_battleship;
extern const NdsSprite16 spr_p_destroyer;
extern const NdsSprite16 spr_p_submarine;
extern const NdsSprite16 spr_p_corvette;
extern const NdsSprite16 spr_p_gunboat;
extern const NdsSprite16 spr_e_carrier;
extern const NdsSprite16 spr_e_battleship;
extern const NdsSprite16 spr_e_destroyer;
extern const NdsSprite16 spr_e_submarine;
extern const NdsSprite16 spr_e_corvette;
extern const NdsSprite16 spr_e_gunboat;
extern const NdsSprite16 spr_sunk_carrier;
extern const NdsSprite16 spr_sunk_battle;
extern const NdsSprite16 spr_sunk_destroy;
extern const NdsSprite16 spr_sunk_sub;
extern const NdsSprite16 spr_sunk_corv;
extern const NdsSprite16 spr_sunk_gunboat;
extern const NdsSprite16 spr_sea_mine;
extern const NdsSprite16 spr_supply_crate;
extern const NdsSprite16 spr_fighter_jet;
extern const NdsSprite16 spr_enemy_jet;
extern const NdsSprite16 spr_explosion;
extern const NdsSprite16 spr_splash;
extern const NdsSprite16 spr_fire_0;
extern const NdsSprite16 spr_fire_1;
extern const NdsSprite16 spr_miss_ring;
extern const NdsSprite16 spr_missile;
extern const NdsSprite16 spr_torpedo;
extern const NdsSprite16 spr_dolphin;
extern const NdsSprite16 spr_seagull;
extern const NdsSprite16 spr_shark;
extern const NdsSprite16 spr_whale;
extern const NdsSprite16 spr_island_trop;
extern const NdsSprite16 spr_island_ice;
extern const NdsSprite16 spr_island_volc;
extern const NdsSprite16 tex_ocean_deep;
extern const NdsSprite16 tex_seabed_trop;
extern const NdsSprite16 tex_seabed_arctic;
extern const NdsSprite16 tex_seabed_volc;
extern const NdsSprite16 tex_seabed_biolum;
#ifdef __cplusplus
}
#endif
#endif /* ASSETS_GFX_H */
