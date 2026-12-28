#include "world/theme_registry.h"

// constructor

// ThemeRegistry::ThemeRegistry()
// └── populates the registry with all currently implemented liminal map themes
ThemeRegistry::ThemeRegistry() {
    registerDefaultThemes();
}

// private initialization helper

// void ThemeRegistry::registerDefaultThemes()
// └── registers Map 1 (Level 0: Endless Yellow Office) with its lighting and height profile
void ThemeRegistry::registerDefaultThemes() {
    themes.clear();

    // map 1: level 0 - endless yellow office
    MapTheme level_zero{};
    level_zero.theme_id = 0;
    level_zero.name = "LEVEL 0: YELLOW OFFICE";
    level_zero.base_ceiling_height = 3.0f;
    level_zero.tall_ceiling_height = 4.4f;
    level_zero.upper_floor_height = 1.0f;

    // warm sickly yellow-grey fog and dimmer ambient so ceiling panels pop
    level_zero.fog_color[0] = 0.11f;
    level_zero.fog_color[1] = 0.10f;
    level_zero.fog_color[2] = 0.06f;
    level_zero.fog_start = 4.0f;
    level_zero.fog_end = 22.0f;

    level_zero.ambient_color[0] = 0.14f;
    level_zero.ambient_color[1] = 0.13f;
    level_zero.ambient_color[2] = 0.09f;

    level_zero.clear_color[0] = 0.08f;
    level_zero.clear_color[1] = 0.07f;
    level_zero.clear_color[2] = 0.04f;

    // warm-white buzzing ceiling fluorescent panels
    level_zero.mini_light_color[0] = 1.0f;
    level_zero.mini_light_color[1] = 0.96f;
    level_zero.mini_light_color[2] = 0.72f;
    level_zero.mini_light_range = 11.5f;
    level_zero.mini_light_spacing = 3;
    level_zero.fixture_style = LightFixtureStyle::ceiling_panel;

    // seamless procedural office textures
    level_zero.wall_texture_style = ProceduralTextureStyle::yellow_wallpaper;
    level_zero.floor_texture_style = ProceduralTextureStyle::damp_carpet;
    level_zero.ceiling_texture_style = ProceduralTextureStyle::drop_ceiling;

    // rare entity liminal tuning with pillars and elevated stepped rooms
    level_zero.rare_enemy_count = 4;
    level_zero.has_pillars = true;
    level_zero.has_stepped_levels = true;

    themes.push_back(level_zero);

    // map 2: habitable parking garage
    MapTheme parking_garage{};
    parking_garage.theme_id = 1;
    parking_garage.name = "HABITABLE PARKING GARAGE";
    parking_garage.base_ceiling_height = 3.2f;
    parking_garage.tall_ceiling_height = 4.8f;
    parking_garage.upper_floor_height = 1.4f;

    // cold concrete fog and dark shadowy ambience
    parking_garage.fog_color[0] = 0.07f;
    parking_garage.fog_color[1] = 0.08f;
    parking_garage.fog_color[2] = 0.09f;
    parking_garage.fog_start = 4.0f;
    parking_garage.fog_end = 26.0f;

    parking_garage.ambient_color[0] = 0.11f;
    parking_garage.ambient_color[1] = 0.12f;
    parking_garage.ambient_color[2] = 0.13f;

    parking_garage.clear_color[0] = 0.05f;
    parking_garage.clear_color[1] = 0.06f;
    parking_garage.clear_color[2] = 0.07f;

    // warm amber hanging sodium-vapor strip lights
    parking_garage.mini_light_color[0] = 1.0f;
    parking_garage.mini_light_color[1] = 0.72f;
    parking_garage.mini_light_color[2] = 0.34f;
    parking_garage.mini_light_range = 13.5f;
    parking_garage.mini_light_spacing = 4;
    parking_garage.fixture_style = LightFixtureStyle::sodium_strip;

    // procedural poured concrete textures
    parking_garage.wall_texture_style = ProceduralTextureStyle::concrete_wall;
    parking_garage.floor_texture_style = ProceduralTextureStyle::concrete_floor;
    parking_garage.ceiling_texture_style = ProceduralTextureStyle::concrete_ceiling;

    parking_garage.rare_enemy_count = 4;
    parking_garage.has_pillars = true;
    parking_garage.has_stepped_levels = true;

    themes.push_back(parking_garage);
}

// query methods

// int ThemeRegistry::getThemeCount() const
// └── returns how many map themes are registered
int ThemeRegistry::getThemeCount() const {
    return static_cast<int>(themes.size());
}

// const MapTheme &ThemeRegistry::getTheme(int index) const
// └── returns the requested theme, clamping safely inside valid bounds
const MapTheme &ThemeRegistry::getTheme(int index) const {
    if (index < 0) {
        return themes.front();
    }
    if (index >= static_cast<int>(themes.size())) {
        return themes.back();
    }
    return themes[static_cast<size_t>(index)];
}
