#ifndef ASSETS_SFX_H
#define ASSETS_SFX_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const int8_t* data;
    uint32_t size;
    uint16_t sampleRate;
    uint8_t loop;
} NdsSfx8;

extern const NdsSfx8 sfx_ocean_loop;
extern const NdsSfx8 sfx_hit;
extern const NdsSfx8 sfx_sink;
extern const NdsSfx8 sfx_splash;
extern const NdsSfx8 sfx_sonar;
extern const NdsSfx8 sfx_torpedo;
extern const NdsSfx8 sfx_jet;
extern const NdsSfx8 sfx_launch;
extern const NdsSfx8 sfx_alert;
extern const NdsSfx8 sfx_victory;
extern const NdsSfx8 sfx_defeat;
extern const NdsSfx8 sfx_seagull;
extern const NdsSfx8 sfx_whale;
#ifdef __cplusplus
}
#endif
#endif /* ASSETS_SFX_H */
