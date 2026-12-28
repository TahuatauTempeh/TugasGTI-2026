#include "world/theme_registry.h"

// constructor

// ThemeRegistry::ThemeRegistry()
// └── populates the registry with all currently implemented liminal map themes
ThemeRegistry::ThemeRegistry() {
    registerDefaultThemes();
}

// private initialization helper

// void ThemeRegistry::registerDefaultThemes()
// └── registers Map 1 (Yellow Office), Map 2 (Parking Garage), and Map 3 (Poolrooms)
void ThemeRegistry::registerDefaultThemes() {
    themes.clear();

    // map 1: level 0 - endless yellow office
    MapTheme level_zero{};
    level_zero.theme_id = 0;
    level_zero.name = "LEVEL 0: YELLOW OFFICE";
    level_zero.base_ceiling_height = 3.0f;
    level_zero.tall_ceiling_height = 4.4f;
    level_zero.upper_floor_height = 1.0f;

    level_zero.fog_color[0] = 0.11f;
    level_zero.fog_color[1] = 0.10f;
    level_zero.fog_color[2] = 0.06f;
    level_zero.fog_start = 6.0f;
    level_zero.fog_end = 42.0f;

    level_zero.ambient_color[0] = 0.14f;
    level_zero.ambient_color[1] = 0.13f;
    level_zero.ambient_color[2] = 0.09f;

    level_zero.clear_color[0] = 0.08f;
    level_zero.clear_color[1] = 0.07f;
    level_zero.clear_color[2] = 0.04f;

    level_zero.mini_light_color[0] = 1.0f;
    level_zero.mini_light_color[1] = 0.96f;
    level_zero.mini_light_color[2] = 0.72f;
    level_zero.mini_light_range = 11.5f;
    level_zero.mini_light_spacing = 3;
    level_zero.fixture_style = LightFixtureStyle::ceiling_panel;

    level_zero.wall_texture_path = "assets/office_wall.jpg";
    level_zero.floor_texture_path = "assets/office_floor.jpg";
    level_zero.ceiling_texture_path = "assets/office_ceiling.jpg";

    level_zero.rare_enemy_count = 8;
    level_zero.has_pillars = true;
    level_zero.has_stepped_levels = true;
    level_zero.has_pit_holes = false;
    level_zero.has_ground_elevation = true;
    level_zero.has_water_pools = false;
    level_zero.max_floor_tiers = 10;

    themes.push_back(level_zero);

    // map 2: habitable parking garage (multi-tier decks + broken floor pit holes)
    MapTheme parking_garage{};
    parking_garage.theme_id = 1;
    parking_garage.name = "HABITABLE PARKING GARAGE";
    parking_garage.base_ceiling_height = 3.2f;
    parking_garage.tall_ceiling_height = 4.8f;
    parking_garage.upper_floor_height = 1.25f;

    parking_garage.fog_color[0] = 0.07f;
    parking_garage.fog_color[1] = 0.08f;
    parking_garage.fog_color[2] = 0.09f;
    parking_garage.fog_start = 6.0f;
    parking_garage.fog_end = 46.0f;

    parking_garage.ambient_color[0] = 0.11f;
    parking_garage.ambient_color[1] = 0.12f;
    parking_garage.ambient_color[2] = 0.13f;

    parking_garage.clear_color[0] = 0.05f;
    parking_garage.clear_color[1] = 0.06f;
    parking_garage.clear_color[2] = 0.07f;

    parking_garage.mini_light_color[0] = 1.0f;
    parking_garage.mini_light_color[1] = 0.72f;
    parking_garage.mini_light_color[2] = 0.34f;
    parking_garage.mini_light_range = 13.5f;
    parking_garage.mini_light_spacing = 4;
    parking_garage.fixture_style = LightFixtureStyle::sodium_strip;

    parking_garage.wall_texture_path = "assets/garage_wall.jpg";
    parking_garage.floor_texture_path = "assets/garage_floor.jpg";
    parking_garage.ceiling_texture_path = "assets/garage_ceiling.jpg";

    parking_garage.rare_enemy_count = 8;
    parking_garage.has_pillars = true;
    parking_garage.has_stepped_levels = true;
    parking_garage.has_pit_holes = true;
    parking_garage.has_ground_elevation = true;
    parking_garage.has_water_pools = false;
    parking_garage.max_floor_tiers = 10;

    themes.push_back(parking_garage);

    // map 3: the poolrooms (bright cyan fog, sunken pools, multi-tiers, and deep pit drains)
    MapTheme poolrooms{};
    poolrooms.theme_id = 2;
    poolrooms.name = "THE POOLROOMS";
    poolrooms.base_ceiling_height = 3.8f;
    poolrooms.tall_ceiling_height = 5.4f;
    poolrooms.upper_floor_height = 1.15f;

    poolrooms.fog_color[0] = 0.50f;
    poolrooms.fog_color[1] = 0.66f;
    poolrooms.fog_color[2] = 0.70f;
    poolrooms.fog_start = 8.0f;
    poolrooms.fog_end = 50.0f;

    poolrooms.ambient_color[0] = 0.44f;
    poolrooms.ambient_color[1] = 0.52f;
    poolrooms.ambient_color[2] = 0.55f;

    poolrooms.clear_color[0] = 0.42f;
    poolrooms.clear_color[1] = 0.58f;
    poolrooms.clear_color[2] = 0.62f;

    poolrooms.mini_light_color[0] = 0.88f;
    poolrooms.mini_light_color[1] = 0.98f;
    poolrooms.mini_light_color[2] = 1.0f;
    poolrooms.mini_light_range = 14.0f;
    poolrooms.mini_light_spacing = 4;
    poolrooms.fixture_style = LightFixtureStyle::ceiling_panel;

    poolrooms.wall_texture_path = "assets/pool_wall.jpg";
    poolrooms.floor_texture_path = "assets/pool_floor.jpg";
    poolrooms.ceiling_texture_path = "assets/pool_ceiling.jpg";

    poolrooms.rare_enemy_count = 5;
    poolrooms.has_pillars = true;
    poolrooms.has_stepped_levels = true;
    poolrooms.has_pit_holes = true;
    poolrooms.has_ground_elevation = true;
    poolrooms.has_water_pools = true;
    poolrooms.max_floor_tiers = 10;

    themes.push_back(poolrooms);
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
