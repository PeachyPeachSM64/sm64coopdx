#ifndef GFX_CC_H
#define GFX_CC_H

#include <stdint.h>
#include <stdbool.h>
#include "gfx.h"

#include "gfx_cc_ext.h"

#define SHADER_INPUT_PRIMITIVE      (1 << 0)
#define SHADER_INPUT_SHADE          (1 << 1)
#define SHADER_INPUT_ENVIRONMENT    (1 << 2)
#define SHADER_INPUT_LOD            (1 << 3)
#define SHADER_INPUT_AMBIENT        (1 << 4)
#define SHADER_INPUT_LIGHTS         (1 << 5)

#define SHADER_INPUT_BITS (0 \
    | SHADER_INPUT_PRIMITIVE \
    | SHADER_INPUT_SHADE \
    | SHADER_INPUT_ENVIRONMENT \
    | SHADER_INPUT_LOD \
    | SHADER_INPUT_AMBIENT \
    | SHADER_INPUT_LIGHTS \
)

// Make sure the type for shader_inputs can hold all shader inputs
typedef uint8_t shader_inputs_t;
static_assert((1llu << (8 * sizeof(shader_inputs_t))) > SHADER_INPUT_BITS, "Type for shader_inputs is not large enough to hold all shader inputs (SHADER_INPUT_BITS)");

// cycle, color/alpha, ABCD
typedef uint8_t ColorCombinerSources[2][2][4];
static_assert(sizeof(ColorCombinerSources) == sizeof(uint32_t[4]));

#pragma pack(1)
struct ColorCombiner {
    ColorCombinerSources ccs;
    shader_inputs_t shader_inputs;
    union {
        struct {
            uint8_t use_alpha      : 1;
            uint8_t use_fog        : 1;
            uint8_t texture_edge   : 1;
            uint8_t use_dither     : 1;
            uint8_t use_2cycle     : 1;
            uint8_t light_map      : 1;
            uint8_t world_geometry : 1;
        };
        uint8_t flags;
    };
    union {
        struct {
            uint8_t cc_type              : 2;
            uint8_t use_noise            : 1;
            uint8_t use_ext_color        : 1;
            uint8_t use_ext_alpha        : 1;
            uint8_t ext_color_alpha_same : 1;
            uint8_t skip_combiner_color  : 1;
            uint8_t skip_combiner_alpha  : 1;
            uint8_t used_textures        : MAX_TEXTURES;
        };
        uint16_t features;
    };
    const struct ExtendedCombiner *ec[2];
};
#pragma pack()

#ifdef __cplusplus
extern "C" {
#endif

void gfx_cc_generate_from_combine_mode(struct ColorCombiner *cc,
    uint8_t ccmux_a0, uint8_t ccmux_b0, uint8_t ccmux_c0, uint8_t ccmux_d0,
    uint8_t acmux_a0, uint8_t acmux_b0, uint8_t acmux_c0, uint8_t acmux_d0,
    uint8_t ccmux_a1, uint8_t ccmux_b1, uint8_t ccmux_c1, uint8_t ccmux_d1,
    uint8_t acmux_a1, uint8_t acmux_b1, uint8_t acmux_c1, uint8_t acmux_d1
);
void gfx_cc_generate_from_sources(struct ColorCombiner *cc, bool alpha,
    uint8_t ccs_a0, uint8_t ccs_b0, uint8_t ccs_c0, uint8_t ccs_d0,
    uint8_t ccs_a1, uint8_t ccs_b1, uint8_t ccs_c1, uint8_t ccs_d1
);
void gfx_cc_load_extended_combiner(struct ColorCombiner *cc, bool alpha, const char *str);
void gfx_cc_update_features(struct ColorCombiner *cc);

#ifdef __cplusplus
}
#endif

#endif
