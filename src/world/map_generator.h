#pragma once

#include <vector>

#include "core/game_config.h"
#include "world/bsp_node.h"
#include "world/map_cell.h"
#include "world/map_theme.h"

class LightManager;
class PropManager;

// generates connected multi-height liminal dungeon layouts with lights, props, and exit
class MapGenerator {
private:
    // minimum partition size before stopping splits
    static constexpr int minimum_region_size = 5;
    // minimum carved room dimension in cells
    static constexpr int minimum_room_size = 3;
    // recursion depth for splitting the map
    static constexpr int bsp_split_depth = 4;

    // private bsp and connectivity helpers
    void splitNode(BspNode *node, int remaining_depth) const;
    void carveRooms(BspNode *node, MapCell grid[map_height][map_width], std::vector<RoomBounds> &rooms, const MapTheme &theme) const;
    bool findRoom(const BspNode *node, RoomBounds &out_room) const;
    void carveCorridor(MapCell grid[map_height][map_width], int start_x, int start_z, int end_x, int end_z, const MapTheme &theme) const;
    void connectRooms(const BspNode *node, MapCell grid[map_height][map_width], const MapTheme &theme) const;
    void floodFill(const MapCell grid[map_height][map_width], int start_x, int start_z, bool visited[map_height][map_width]) const;
    void ensureConnectivity(MapCell grid[map_height][map_width], const MapTheme &theme) const;
    void sealOuterBorders(MapCell grid[map_height][map_width], const MapTheme &theme) const;

    // private section decoration helpers
    void applyRoomSections(MapCell grid[map_height][map_width], const std::vector<RoomBounds> &rooms, const MapTheme &theme, PropManager &prop_manager) const;
    void placeRampsAroundElevated(MapCell grid[map_height][map_width], const MapTheme &theme) const;
    void placePitHolesAndWater(MapCell grid[map_height][map_width], const std::vector<RoomBounds> &rooms, const MapTheme &theme) const;
    void placeMiniLights(const MapCell grid[map_height][map_width], const std::vector<RoomBounds> &rooms, const MapTheme &theme, LightManager &light_manager) const;
    void placeExitPortal(MapCell grid[map_height][map_width]) const;

public:
    // generation entry point
    void generate(
        MapCell grid[map_height][map_width],
        const MapTheme &theme,
        LightManager &light_manager,
        PropManager &prop_manager
    ) const;
};
