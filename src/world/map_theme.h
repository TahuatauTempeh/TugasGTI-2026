#pragma once

#include <string>

// selects which glowing mesh fixture is drawn for a map's mini lights
enum class LightFixtureStyle {
    ceiling_panel,
    sodium_strip,
    hanging_bulb,
    streetlamp,
    emergency_red,
    desk_lamp
};

// selects which procedural 3d prop mesh to place in the world
enum class PropType {
    office_pillar,
    garage_pillar,
    office_desk,
    pine_tree,
    leafy_tree,
    streetlamp_post
};

// selects which seamless procedural texture set to synthesize in memory
enum class ProceduralTextureStyle {
    yellow_wallpaper,
    damp_carpet,
    drop_ceiling,
    concrete_wall,
    concrete_floor,
    concrete_ceiling,
    pool_tile
};

// data-driven recipe defining atmosphere, heights, lighting, and textures for one liminal map
struct MapTheme {
    // zero-based map identifier
    int theme_id;
    // short display title shown on the hud
    std::string name;

    // vertical geometry heights in world units
    float base_ceiling_height;
    float tall_ceiling_height;
    float upper_floor_height;

    // atmosphere fog and ambient light settings
    float fog_color[3];
    float fog_start;
    float fog_end;
    float ambient_color[3];
    float clear_color[3];

    // local mini-light settings
    float mini_light_color[3];
    float mini_light_range;
    int mini_light_spacing;
    LightFixtureStyle fixture_style;

    // procedural texture choices
    ProceduralTextureStyle wall_texture_style;
    ProceduralTextureStyle floor_texture_style;
    ProceduralTextureStyle ceiling_texture_style;

    // gameplay and section toggles
    int rare_enemy_count;
    bool has_pillars;
    bool has_stepped_levels;
};
