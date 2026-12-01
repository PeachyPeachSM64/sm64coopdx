#include "gfx_shaders.h"

#include "game/game_init.h"

#define tsizeof(_type_, _member_) sizeof(((_type_ *)0)->_member_)
#define countof(_type_, _member_) (tsizeof(_type_, _member_) / tsizeof(_type_, _member_[0]))

#define shader_data_type(_type_, _member_) \
    _Generic(((_type_ *)0)->_member_, \
        int8_t:   SHADER_DATA_TYPE_INT8, \
        uint8_t:  SHADER_DATA_TYPE_UINT8, \
        int16_t:  SHADER_DATA_TYPE_INT16, \
        uint16_t: SHADER_DATA_TYPE_UINT16, \
        int32_t:  SHADER_DATA_TYPE_INT32, \
        uint32_t: SHADER_DATA_TYPE_UINT32, \
        float:    SHADER_DATA_TYPE_FLOAT \
    )

// float x
#define single_comp(_type_, _member_) \
    .type = shader_data_type(_type_, _member_), \
    .offset = offsetof(_type_, _member_), \
    .count = 1, \
    .components = 1, \
    .stride = tsizeof(_type_, _member_)

// float4 x
#define multi_comp(_type_, _member_) \
    .type = shader_data_type(_type_, _member_[0]), \
    .offset = offsetof(_type_, _member_), \
    .count = 1, \
    .components = countof(_type_, _member_), \
    .stride = tsizeof(_type_, _member_)

// float x[2]
#define array_single_comp(_type_, _member_) \
    .type = shader_data_type(_type_, _member_[0]), \
    .offset = offsetof(_type_, _member_), \
    .count = countof(_type_, _member_), \
    .components = 1, \
    .stride = tsizeof(_type_, _member_[0])

// float4 x[2]
#define array_multi_comp(_type_, _member_) \
    .type = shader_data_type(_type_, _member_[0][0]), \
    .offset = offsetof(_type_, _member_), \
    .count = countof(_type_, _member_), \
    .components = countof(_type_, _member_[0]), \
    .stride = tsizeof(_type_, _member_[0])

typedef int int4[4];
typedef float float4[4];

//
// Attibutes
//

enum VertexAttrib {
    ATTRIBUTE_POS,
    ATTRIBUTE_TEX_COORDS,
    ATTRIBUTE_INPUTS,
    ATTRIBUTE_FEATURES,
    ATTRIBUTE_LIGHTS,
    MAX_ATTRIBUTES,
    MAX_ATTRIBUTES_VANILLA = ATTRIBUTE_FEATURES + 1,
};

struct VertexAttribsData {
    float4 pos;
    float4 tex_coords[PACKED_2(MAX_TEXTURES)];
    int4 inputs;
    int4 features;
    int4 lights[PACKED_4(MAX_ACTIVE_LIGHTS)];
};

struct VertexAttribsDataVanilla {
    float4 pos;
    float4 tex_coords[PACKED_2(2)];
    int4 inputs;
    int4 features;
};

// Everything must stay aligned to 16-byte boundaries
static_assert(offsetof(struct VertexAttribsData, pos) % 16 == 0);
static_assert(offsetof(struct VertexAttribsData, tex_coords) % 16 == 0);
static_assert(offsetof(struct VertexAttribsData, inputs) % 16 == 0);
static_assert(offsetof(struct VertexAttribsData, features) % 16 == 0);
static_assert(offsetof(struct VertexAttribsData, lights) % 16 == 0);
static_assert(sizeof(struct VertexAttribsData) % 16 == 0);
static_assert(offsetof(struct VertexAttribsDataVanilla, pos) % 16 == 0);
static_assert(offsetof(struct VertexAttribsDataVanilla, tex_coords) % 16 == 0);
static_assert(offsetof(struct VertexAttribsDataVanilla, inputs) % 16 == 0);
static_assert(offsetof(struct VertexAttribsDataVanilla, features) % 16 == 0);
static_assert(sizeof(struct VertexAttribsDataVanilla) % 16 == 0);

static const struct ShaderDataProperties VERTEX_ATTRIBS[][MAX_ATTRIBUTES] = {{
    [ATTRIBUTE_POS]        = { "aVtxPos",    multi_comp(struct VertexAttribsData, pos)              },
    [ATTRIBUTE_TEX_COORDS] = { "aTexCoords", array_multi_comp(struct VertexAttribsData, tex_coords) },
    [ATTRIBUTE_INPUTS]     = { "aInputs",    multi_comp(struct VertexAttribsData, inputs)           },
    [ATTRIBUTE_FEATURES]   = { "aFeatures",  multi_comp(struct VertexAttribsData, features)         },
    [ATTRIBUTE_LIGHTS]     = { "aLights",    array_multi_comp(struct VertexAttribsData, lights)     },
},{
    [ATTRIBUTE_POS]        = { "aVtxPos",    multi_comp(struct VertexAttribsDataVanilla, pos)              },
    [ATTRIBUTE_TEX_COORDS] = { "aTexCoords", array_multi_comp(struct VertexAttribsDataVanilla, tex_coords) },
    [ATTRIBUTE_INPUTS]     = { "aInputs",    multi_comp(struct VertexAttribsDataVanilla, inputs)           },
    [ATTRIBUTE_FEATURES]   = { "aFeatures",  multi_comp(struct VertexAttribsDataVanilla, features)         },
}};

const struct ShaderDataProperties *gfx_shaders_get_attrib_properties(size_t attrib, uint8_t cc_type) {
    if (attrib >= gfx_shaders_get_num_attribs(cc_type)) { return NULL; }
    return &VERTEX_ATTRIBS[cc_type == CC_TYPE_VANILLA][attrib];
}

size_t gfx_shaders_get_num_attribs(uint8_t cc_type) {
    return cc_type == CC_TYPE_VANILLA ? MAX_ATTRIBUTES_VANILLA : MAX_ATTRIBUTES;
}

static void gfx_shaders_pack_attribs(const struct VertexAttribs *attribs, float4 pos, float4 *tex_coords, int4 inputs, int4 features, int4 *lights, uint8_t cc_type) {

    // Pos
    pos[0] = attribs->pos[0];
    pos[1] = attribs->pos[1];
    pos[2] = attribs->pos[2];
    pos[3] = attribs->pos[3];

    // Tex coords
    int num_textures = cc_type == CC_TYPE_VANILLA ? 2 : MAX_TEXTURES;
    for (int i = 0; i < num_textures; ++i) {
        PACKED_SET_2(tex_coords, i, 0, attribs->tex_coords[i][0]);
        PACKED_SET_2(tex_coords, i, 1, attribs->tex_coords[i][1]);
    }

    // Shader inputs
    inputs[0] = (
        _SHIFTL(attribs->primitive[0], 24, 8) |
        _SHIFTL(attribs->primitive[1], 16, 8) |
        _SHIFTL(attribs->primitive[2],  8, 8) |
        _SHIFTL(attribs->primitive[3],  0, 8)
    );
    inputs[1] = (
        _SHIFTL(attribs->shade[0], 24, 8) |
        _SHIFTL(attribs->shade[1], 16, 8) |
        _SHIFTL(attribs->shade[2],  8, 8) |
        _SHIFTL(attribs->shade[3],  0, 8)
    );
    inputs[2] = (
        _SHIFTL(attribs->environment[0], 24, 8) |
        _SHIFTL(attribs->environment[1], 16, 8) |
        _SHIFTL(attribs->environment[2],  8, 8) |
        _SHIFTL(attribs->environment[3],  0, 8)
    );
    inputs[3] = (
        _SHIFTL(attribs->ambient[0], 24, 8) |
        _SHIFTL(attribs->ambient[1], 16, 8) |
        _SHIFTL(attribs->ambient[2],  8, 8) |
        _SHIFTL(attribs->lod,         0, 8)
    );

    // Lights
    if (cc_type != CC_TYPE_VANILLA && lights != NULL) {
        for (int i = 0; i < MAX_ACTIVE_LIGHTS; ++i) {
            PACKED_SET_4(lights, i, (
                _SHIFTL(attribs->lights[i][0], 24, 8) |
                _SHIFTL(attribs->lights[i][1], 16, 8) |
                _SHIFTL(attribs->lights[i][2],  8, 8) |
                _SHIFTL(attribs->lights[i][3],  0, 8)
            ));
        }
    }

    // Features
    features[0] = (
        _SHIFTL(attribs->fog[0], 24, 8) |
        _SHIFTL(attribs->fog[1], 16, 8) |
        _SHIFTL(attribs->fog[2],  8, 8) |
        _SHIFTL(attribs->fog[3],  0, 8)
    );
    features[1] = (
        _SHIFTL(attribs->light_map[0], 16, 16) |
        _SHIFTL(attribs->light_map[1],  0, 16)
    );
}

void *gfx_shaders_get_attribs_data(const struct VertexAttribs *attribs, size_t count, uint8_t cc_type) {
    static struct VertexAttribsData sVertexAttribsData[MAX_BUFFERED_VERTS];
    static struct VertexAttribsDataVanilla sVertexAttribsDataVanilla[MAX_BUFFERED_VERTS];
    if (!attribs || count > MAX_BUFFERED_VERTS) { return NULL; }

    if (cc_type == CC_TYPE_VANILLA) {
        for (size_t i = 0; i < count; ++i) {
            struct VertexAttribsDataVanilla *data = sVertexAttribsDataVanilla + i;
            gfx_shaders_pack_attribs(attribs + i, data->pos, data->tex_coords, data->inputs, data->features, NULL, cc_type);
        }
        return sVertexAttribsDataVanilla;
    }

    for (size_t i = 0; i < count; ++i) {
        struct VertexAttribsData *data = sVertexAttribsData + i;
        gfx_shaders_pack_attribs(attribs + i, data->pos, data->tex_coords, data->inputs, data->features, data->lights, cc_type);
    }
    return sVertexAttribsData;
}

size_t gfx_shaders_get_attribs_stride(uint8_t cc_type) {
    return cc_type == CC_TYPE_VANILLA ? sizeof(struct VertexAttribsDataVanilla) : sizeof(struct VertexAttribsData);
}

//
// Uniforms
//

enum ShaderUniform {
    UNIFORM_CCS,
    UNIFORM_TEX_PROPERTIES,
    UNIFORM_FEATURES,
    UNIFORM_SHADER_FLAG_VALUES,
    MAX_UNIFORMS,
};

struct ShaderUniformsData {
    int4 ccs;
    int4 tex_properties[MAX_TEXTURES]; // width, height, filter
    int4 features; // ccf, noise_random_seed, light_map_color, shader_flags
    float4 shader_flag_values[PACKED_4(SHADER_FLAG_MAX)];
};

struct ShaderUniformsDataVanilla {
    int4 ccs;
    int4 tex_properties[2]; // width, height, filter
    int4 features; // ccf, noise_random_seed, light_map_color, shader_flags
    float4 shader_flag_values[PACKED_4(SHADER_FLAG_MAX)];
};

// Everything must stay aligned to 16-byte boundaries
static_assert(offsetof(struct ShaderUniformsData, ccs) % 16 == 0);
static_assert(offsetof(struct ShaderUniformsData, tex_properties) % 16 == 0);
static_assert(offsetof(struct ShaderUniformsData, features) % 16 == 0);
static_assert(offsetof(struct ShaderUniformsData, shader_flag_values) % 16 == 0);
static_assert(sizeof(struct ShaderUniformsData) % 16 == 0);
static_assert(offsetof(struct ShaderUniformsDataVanilla, ccs) % 16 == 0);
static_assert(offsetof(struct ShaderUniformsDataVanilla, tex_properties) % 16 == 0);
static_assert(offsetof(struct ShaderUniformsDataVanilla, features) % 16 == 0);
static_assert(offsetof(struct ShaderUniformsDataVanilla, shader_flag_values) % 16 == 0);
static_assert(sizeof(struct ShaderUniformsDataVanilla) % 16 == 0);

static const struct ShaderDataProperties SHADER_UNIFORMS[][MAX_UNIFORMS] = {{
    [UNIFORM_CCS]                = { "uCCS",              multi_comp(struct ShaderUniformsData, ccs)                      },
    [UNIFORM_TEX_PROPERTIES]     = { "uTexProperties",    array_multi_comp(struct ShaderUniformsData, tex_properties)     },
    [UNIFORM_FEATURES]           = { "uFeatures",         multi_comp(struct ShaderUniformsData, features)                 },
    [UNIFORM_SHADER_FLAG_VALUES] = { "uShaderFlagValues", array_multi_comp(struct ShaderUniformsData, shader_flag_values) },
},{
    [UNIFORM_CCS]                = { "uCCS",              multi_comp(struct ShaderUniformsDataVanilla, ccs)                      },
    [UNIFORM_TEX_PROPERTIES]     = { "uTexProperties",    array_multi_comp(struct ShaderUniformsDataVanilla, tex_properties)     },
    [UNIFORM_FEATURES]           = { "uFeatures",         multi_comp(struct ShaderUniformsDataVanilla, features)                 },
    [UNIFORM_SHADER_FLAG_VALUES] = { "uShaderFlagValues", array_multi_comp(struct ShaderUniformsDataVanilla, shader_flag_values) },
}};

const struct ShaderDataProperties *gfx_shaders_get_uniform_properties(size_t uniform, uint8_t cc_type) {
    if (uniform >= gfx_shaders_get_num_uniforms(cc_type)) { return NULL; }
    return &SHADER_UNIFORMS[cc_type == CC_TYPE_VANILLA][uniform];
}

size_t gfx_shaders_get_num_uniforms(UNUSED uint8_t cc_type) {
    return MAX_UNIFORMS;
}

static void gfx_shaders_pack_uniforms(const struct ShaderUniforms *uniforms, int4 ccs, int4 *tex_properties, int4 features, float4 *shader_flag_values, uint8_t cc_type) {

    // CC sources
    for (int cycle = 0; cycle < 2; ++cycle)
    for (int i = 0; i < 2; ++i) {
        ccs[2 * cycle + i] = (
            _SHIFTL(uniforms->ccs[cycle][i][0], 24, 8) |
            _SHIFTL(uniforms->ccs[cycle][i][1], 16, 8) |
            _SHIFTL(uniforms->ccs[cycle][i][2],  8, 8) |
            _SHIFTL(uniforms->ccs[cycle][i][3],  0, 8)
        );
    }

    // Tex properties
    int num_textures = cc_type == CC_TYPE_VANILLA ? 2 : MAX_TEXTURES;
    for (int i = 0; i < num_textures; ++i) {
        tex_properties[i][0] = uniforms->tex_properties[i].width;
        tex_properties[i][1] = uniforms->tex_properties[i].height;
        tex_properties[i][2] = uniforms->tex_properties[i].filter;
    }

    // Features
    features[0] = uniforms->ccf;
    features[1] = uniforms->noise_random_seed;
    features[2] = (
        _SHIFTL(uniforms->light_map_color[0], 24, 8) |
        _SHIFTL(uniforms->light_map_color[1], 16, 8) |
        _SHIFTL(uniforms->light_map_color[2],  8, 8) |
        0xFF
    );
    features[3] = uniforms->shader_flags;

    // Shader flag values
    for (int i = 0; i < SHADER_FLAG_MAX; ++i) {
        PACKED_SET_4(shader_flag_values, i, uniforms->shader_flag_values[i]);
    }
}

void *gfx_shaders_get_uniforms_data(const struct ShaderUniforms *uniforms, uint8_t cc_type) {
    static struct ShaderUniformsData sShaderUniformsData;
    static struct ShaderUniformsDataVanilla sShaderUniformsDataVanilla;
    if (!uniforms) { return NULL; }

    if (cc_type == CC_TYPE_VANILLA) {
        struct ShaderUniformsDataVanilla *data = &sShaderUniformsDataVanilla;
        gfx_shaders_pack_uniforms(uniforms, data->ccs, data->tex_properties, data->features, data->shader_flag_values, cc_type);
        return &sShaderUniformsDataVanilla;
    }

    struct ShaderUniformsData *data = &sShaderUniformsData;
    gfx_shaders_pack_uniforms(uniforms, data->ccs, data->tex_properties, data->features, data->shader_flag_values, cc_type);
    return &sShaderUniformsData;
}

size_t gfx_shaders_get_uniforms_stride(uint8_t cc_type) {
    return cc_type == CC_TYPE_VANILLA ? sizeof(struct ShaderUniformsDataVanilla) : sizeof(struct ShaderUniformsData);
}

void gfx_shaders_update_uniforms(struct ShaderUniforms *uniforms, const struct ColorCombiner *cc, const struct TextureProperties *texture, uint8_t tile) {
    if (!uniforms || (!cc && (!texture || tile >= MAX_TEXTURES))) { return; }

    // CC sources
    if (cc) {
        memcpy(uniforms->ccs, cc->ccs, sizeof(uniforms->ccs));
    }

    // CC features
    if (cc) {
        uniforms->ccf = 0;
        uniforms->ccf |= (cc->use_noise << CCF_USE_NOISE);
        uniforms->ccf |= (cc->use_alpha << CCF_USE_ALPHA);
        uniforms->ccf |= (cc->use_fog << CCF_USE_FOG);
        uniforms->ccf |= (cc->texture_edge << CCF_TEX_EDGE);
        uniforms->ccf |= (cc->use_dither << CCF_USE_DITHER);
        uniforms->ccf |= (cc->use_2cycle << CCF_USE_2CYCLE);
        uniforms->ccf |= (cc->light_map << CCF_LIGHT_MAP);
        uniforms->ccf |= (cc->world_geometry << CCF_WORLD_GEOMETRY);
        uniforms->ccf |= (cc->use_ext_color << CCF_USE_EXT_COLOR);
        uniforms->ccf |= (cc->use_ext_alpha << CCF_USE_EXT_ALPHA);
        uniforms->ccf |= (cc->ext_color_alpha_same << CCF_EXT_COLOR_ALPHA_SAME);
        uniforms->ccf |= (cc->skip_combiner_color << CCF_SKIP_COMBINER_COLOR);
        uniforms->ccf |= (cc->skip_combiner_alpha << CCF_SKIP_COMBINER_ALPHA);
        uniforms->ccf |= (cc->used_textures << CCF_USED_TEXTURE);
    }

    // Tex properties
    if (texture) {
        uniforms->tex_properties[tile].width = texture->width;
        uniforms->tex_properties[tile].height = texture->height;
        uniforms->tex_properties[tile].filter = texture->filter;
    }

    // Noise
    if (cc && ((cc->use_alpha && cc->use_dither) || cc->use_noise)) {
        uniforms->noise_random_seed = gGlobalTimer;
    }

    // Light map
    if (cc && cc->light_map) {
        uniforms->light_map_color[0] = gVertexColor[0];
        uniforms->light_map_color[1] = gVertexColor[1];
        uniforms->light_map_color[2] = gVertexColor[2];
    }

    // Global shader effects
    if (cc && cc->world_geometry) {
        uniforms->shader_flags = 0;
        for (int i = 0; i < SHADER_FLAG_MAX; ++i) {
            uniforms->shader_flags |= (gShaderFlags[i] << i);
            uniforms->shader_flag_values[i] = gShaderFlagValues[i];
        }
    }

    uniforms->dirty = true;
}

//
// Extended combiners
//

typedef uint32_t ExtendedCombinerOpsData[PACKED_16(CC_EXT_MAX_OPS)][4];
typedef float ExtendedCombinerConstantsData[CC_EXT_MAX_CONSTANTS][4];

// Everything must stay aligned to 16-byte boundaries
static_assert(sizeof(ExtendedCombinerOpsData) % 16 == 0);
static_assert(sizeof(ExtendedCombinerConstantsData) % 16 == 0);

static void gfx_shaders_pack_extended_combiner_ops(ExtendedCombinerOpsData data, const struct ExtendedCombiner *ec) {
    if (!ec) {
        memset(data, 0xFF, sizeof(ExtendedCombinerOpsData));
        return;
    }
    for (int i = 0; i < ARRAY_COUNT(ec->ops); ++i) {
        PACKED_SET_16(data, i, ec->ops[i]);
    }
}

static void gfx_shaders_pack_extended_combiner_constants(ExtendedCombinerConstantsData data, const struct ExtendedCombiner *ec) {
    if (!ec) {
        memset(data, 0, sizeof(ExtendedCombinerConstantsData));
        return;
    }
    memcpy(data, ec->constants, sizeof(ExtendedCombinerConstantsData));
}

void *gfx_shaders_get_extended_combiners_ops_data(const struct ExtendedCombiners *ecs) {
    static ExtendedCombinerOpsData sExtendedCombinerOpsData[2];
    if (!ecs) { return NULL; }

    gfx_shaders_pack_extended_combiner_ops(sExtendedCombinerOpsData[0], ecs->color);
    gfx_shaders_pack_extended_combiner_ops(sExtendedCombinerOpsData[1], ecs->alpha);

    return sExtendedCombinerOpsData;
}

size_t gfx_shaders_get_extended_combiners_ops_stride() {
    return sizeof(ExtendedCombinerOpsData);
}

void *gfx_shaders_get_extended_combiners_constants_data(const struct ExtendedCombiners *ecs) {
    static ExtendedCombinerConstantsData sExtendedCombinerConstantsData[2];
    if (!ecs) { return NULL; }

    gfx_shaders_pack_extended_combiner_constants(sExtendedCombinerConstantsData[0], ecs->color);
    gfx_shaders_pack_extended_combiner_constants(sExtendedCombinerConstantsData[1], ecs->alpha);

    return sExtendedCombinerConstantsData;
}

size_t gfx_shaders_get_extended_combiners_constants_stride() {
    return sizeof(ExtendedCombinerConstantsData);
}

void gfx_shaders_update_extended_combiners(struct ExtendedCombiners *ecs, const struct ColorCombiner *cc) {
    bool update_color = cc->use_ext_color;
    bool update_alpha = cc->use_ext_alpha && !cc->ext_color_alpha_same;

    // Update buffer only when necessary
    if ((!update_color || ecs->color == cc->ec[0]) &&
        (!update_alpha || ecs->alpha == cc->ec[1])) {
        return;
    }

    ecs->color = cc->ec[0];
    ecs->alpha = cc->ec[1];
    ecs->dirty = true;
}
