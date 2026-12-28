#pragma once

#include "core/game_config.h"
#include "entities/player.h"
#include "rendering/texture_manager.h"
#include "world/game_map.h"

// renders the 3d camera view, distance-culled floors, multi-story atriums, water, and walls
class WorldRenderer {
private:
    // private helpers
    void computeViewBounds(const Player &player, int &min_x, int &max_x, int &min_z, int &max_z) const;
    void drawWallFaces(const GameMap &game_map, int cell_x, int cell_z) const;
    void drawFloorAndRiser(const GameMap &game_map, int cell_x, int cell_z) const;
    void drawWaterSurfaces(const GameMap &game_map, int min_x, int max_x, int min_z, int max_z) const;
    void drawCeiling(const GameMap &game_map, int cell_x, int cell_z) const;
    void drawCeilingDrops(const GameMap &game_map, int cell_x, int cell_z) const;
    void drawAtriumBalconies(const GameMap &game_map, int min_x, int max_x, int min_z, int max_z) const;
    void drawExitPortal(const GameMap &game_map, int cell_x, int cell_z) const;

public:
    // camera and world rendering methods
    void applyCamera(const Player &player, int window_width, int window_height) const;
    void drawFloorAndCeiling(const GameMap &game_map, const Player &player, const TextureManager &texture_manager) const;
    void drawMaze(const GameMap &game_map, const Player &player, const TextureManager &texture_manager) const;
};
