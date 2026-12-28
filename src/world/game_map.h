#pragma once

#include "core/game_config.h"
#include "world/map_cell.h"
#include "world/map_generator.h"
#include "world/map_theme.h"

class LightManager;
class PropManager;

// owns the active multi-height map grid and provides collision, height, pit, and sight queries
class GameMap {
private:
    // 2d grid storing cell types, heights, and section ids
    MapCell grid[map_height][map_width];
    // theme used to build the current level
    MapTheme active_theme;
    // helper object that builds each new maze
    MapGenerator generator;

public:
    // constructor
    GameMap();

    // generation method
    void generate(const MapTheme &theme, LightManager &light_manager, PropManager &prop_manager);

    // query methods
    MapCell getCell(int cell_x, int cell_z) const;
    bool isWall(int cell_x, int cell_z) const;
    bool isPitAt(float world_x, float world_z) const;
    int worldToCell(float world_coordinate) const;
    float getFloorHeightAt(float world_x, float world_z) const;
    bool canStandAt(float world_x, float world_z, float radius) const;
    bool isSafeForEnemy(float world_x, float world_z, float radius) const;
    bool canStepTo(float current_floor_y, float world_x, float world_z, float radius) const;
    bool isExitAt(float world_x, float world_z) const;
    bool hasLineOfSight(float start_x, float start_z, float end_x, float end_z) const;
    const MapTheme &getActiveTheme() const;
};
