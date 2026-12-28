#include "world/game_map.h"

// private helper

// int GameMap::cellIndex(int cell_x, int cell_z)
// └── converts grid coordinates into the flat heap vector index
int GameMap::cellIndex(int cell_x, int cell_z) {
    return cell_z * map_width + cell_x;
}

// constructor

// GameMap::GameMap()
// └── initializes the heap-backed grid with solid walls until generate is called
GameMap::GameMap() : grid(static_cast<size_t>(map_width * map_height)), active_theme{} {
    MapCell default_wall{CellType::wall, 0.0f, 0.0f, wall_height, 0, 1, 0};
    std::fill(grid.begin(), grid.end(), default_wall);
}

// generation method

// void GameMap::generate(...)
// └── asks MapGenerator to build a fresh 10x multi-floor map using the chosen theme
void GameMap::generate(const MapTheme &theme, LightManager &light_manager, PropManager &prop_manager) {
    active_theme = theme;
    generator.generate(grid, active_theme, light_manager, prop_manager);
}

// query methods

// MapCell GameMap::getCell(int cell_x, int cell_z) const
// └── returns the cell data or a solid wall cell if out of bounds
MapCell GameMap::getCell(int cell_x, int cell_z) const {
    if (cell_x < 0 || cell_x >= map_width || cell_z < 0 || cell_z >= map_height) {
        return {CellType::wall, 0.0f, 0.0f, active_theme.base_ceiling_height, 0, 1, 0};
    }
    return grid[static_cast<size_t>(cellIndex(cell_x, cell_z))];
}

// bool GameMap::isWall(int cell_x, int cell_z) const
// └── returns true if the cell is out of bounds or contains a solid wall
bool GameMap::isWall(int cell_x, int cell_z) const {
    if (cell_x < 0 || cell_x >= map_width || cell_z < 0 || cell_z >= map_height) {
        return true;
    }
    return grid[static_cast<size_t>(cellIndex(cell_x, cell_z))].type == CellType::wall;
}

// bool GameMap::isPitAt(float world_x, float world_z) const
// └── returns true when the given world position lies inside a floor pit hole
bool GameMap::isPitAt(float world_x, float world_z) const {
    MapCell cell = getCell(worldToCell(world_x), worldToCell(world_z));
    return cell.type == CellType::pit_hole;
}

// int GameMap::worldToCell(float world_coordinate) const
// └── converts a world position to its grid index using floor rounding
int GameMap::worldToCell(float world_coordinate) const {
    return static_cast<int>(std::floor(world_coordinate / cell_size));
}

// float GameMap::getFloorHeightAt(float world_x, float world_z) const
// └── returns exact walkable floor height, interpolating ramps and dropping pits to -10
float GameMap::getFloorHeightAt(float world_x, float world_z) const {
    int cell_x = worldToCell(world_x);
    int cell_z = worldToCell(world_z);
    MapCell cell = getCell(cell_x, cell_z);

    if (cell.type == CellType::wall) {
        return 0.0f;
    }
    if (cell.type == CellType::pit_hole) {
        return -10.0f;
    }

    float local_x = (world_x / cell_size) - static_cast<float>(cell_x);
    float local_z = (world_z / cell_size) - static_cast<float>(cell_z);
    float delta_h = cell.ramp_target_height - cell.floor_height;

    if (cell.type == CellType::ramp_north) {
        return cell.floor_height + (1.0f - local_z) * delta_h;
    }
    if (cell.type == CellType::ramp_south) {
        return cell.floor_height + local_z * delta_h;
    }
    if (cell.type == CellType::ramp_east) {
        return cell.floor_height + local_x * delta_h;
    }
    if (cell.type == CellType::ramp_west) {
        return cell.floor_height + (1.0f - local_x) * delta_h;
    }

    return cell.floor_height;
}

// float GameMap::getCeilingHeightAt(float world_x, float world_z, float radius) const
// └── returns the lowest ceiling height across the player's footprint to prevent roof clipping
float GameMap::getCeilingHeightAt(float world_x, float world_z, float radius) const {
    MapCell center_cell = getCell(worldToCell(world_x), worldToCell(world_z));
    float min_ceiling = center_cell.type != CellType::wall ? center_cell.ceiling_height : active_theme.base_ceiling_height;

    const float offset_x[4] = {-radius, radius, -radius, radius};
    const float offset_z[4] = {-radius, -radius, radius, radius};
    for (int index = 0; index < 4; index++) {
        MapCell corner_cell = getCell(worldToCell(world_x + offset_x[index]), worldToCell(world_z + offset_z[index]));
        if (corner_cell.type != CellType::wall && corner_cell.ceiling_height < min_ceiling) {
            min_ceiling = corner_cell.ceiling_height;
        }
    }
    return min_ceiling;
}

// bool GameMap::canStandAt(float world_x, float world_z, float radius) const
// └── checks all four corners of a bounding box against solid walls
bool GameMap::canStandAt(float world_x, float world_z, float radius) const {
    return !isWall(worldToCell(world_x - radius), worldToCell(world_z - radius))
        && !isWall(worldToCell(world_x + radius), worldToCell(world_z - radius))
        && !isWall(worldToCell(world_x - radius), worldToCell(world_z + radius))
        && !isWall(worldToCell(world_x + radius), worldToCell(world_z + radius));
}

// bool GameMap::isSafeForEnemy(float world_x, float world_z, float radius) const
// └── ensures enemies never spawn on or walk into solid walls or floor pit holes
bool GameMap::isSafeForEnemy(float world_x, float world_z, float radius) const {
    if (!canStandAt(world_x, world_z, radius)) {
        return false;
    }
    return getCell(worldToCell(world_x - radius), worldToCell(world_z - radius)).type != CellType::pit_hole
        && getCell(worldToCell(world_x + radius), worldToCell(world_z - radius)).type != CellType::pit_hole
        && getCell(worldToCell(world_x - radius), worldToCell(world_z + radius)).type != CellType::pit_hole
        && getCell(worldToCell(world_x + radius), worldToCell(world_z + radius)).type != CellType::pit_hole;
}

// bool GameMap::canStepTo(float current_floor_y, float world_x, float world_z, float radius) const
// └── blocks walls and steep ledges while allowing smooth ramp climbing and falling into pits
bool GameMap::canStepTo(float current_floor_y, float world_x, float world_z, float radius) const {
    if (!canStandAt(world_x, world_z, radius)) {
        return false;
    }

    if (isPitAt(world_x, world_z)) {
        return true;
    }

    MapCell target_cell = getCell(worldToCell(world_x), worldToCell(world_z));
    bool is_ramp = (target_cell.type == CellType::ramp_north || target_cell.type == CellType::ramp_south
        || target_cell.type == CellType::ramp_east || target_cell.type == CellType::ramp_west);

    float target_floor_y = getFloorHeightAt(world_x, world_z);
    // give ramps a slightly more generous step-up threshold so climbing feels effortless
    float max_step_up = is_ramp ? 0.95f : 0.55f;
    if (target_floor_y - current_floor_y > max_step_up) {
        return false;
    }
    return true;
}

// bool GameMap::isExitAt(float world_x, float world_z) const
// └── returns true when the player stands inside the map's exit portal tile
bool GameMap::isExitAt(float world_x, float world_z) const {
    MapCell cell = getCell(worldToCell(world_x), worldToCell(world_z));
    return cell.type == CellType::exit_portal;
}

// bool GameMap::hasLineOfSight(float start_x, float start_z, float end_x, float end_z) const
// └── marches along a segment and returns false if any wall blocks the view
bool GameMap::hasLineOfSight(float start_x, float start_z, float end_x, float end_z) const {
    float delta_x = end_x - start_x;
    float delta_z = end_z - start_z;
    float distance = std::sqrt(delta_x * delta_x + delta_z * delta_z);

    int step_count = static_cast<int>(distance / (cell_size * 0.25f)) + 1;
    for (int step = 1; step < step_count; step++) {
        float ratio = static_cast<float>(step) / static_cast<float>(step_count);
        float sample_x = start_x + delta_x * ratio;
        float sample_z = start_z + delta_z * ratio;

        if (isWall(worldToCell(sample_x), worldToCell(sample_z))) {
            return false;
        }
    }

    return true;
}

// const MapTheme &GameMap::getActiveTheme() const
// └── returns the active theme used to generate this map
const MapTheme &GameMap::getActiveTheme() const {
    return active_theme;
}
