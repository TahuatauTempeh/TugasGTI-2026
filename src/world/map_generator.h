#pragma once

#include <cstdint>
#include <vector>

#include "core/game_config.h"
#include "world/bsp_node.h"
#include "world/map_cell.h"
#include "world/map_theme.h"

class LightManager;
class PropManager;

// generates massive 10x multi-floor liminal layouts with open atriums, lights, props, and exit
class MapGenerator {
private:
    // minimum partition size before stopping splits
    static constexpr int minimum_region_size = 8;
    // minimum carved room dimension in cells
    static constexpr int minimum_room_size = 5;
    // recursion depth for splitting the 160x160 map into many distinct wings
    static constexpr int bsp_split_depth = 7;

    // index helper for flat heap grid storage
    static size_t cellIndex(int cell_x, int cell_z);

    // private bsp and connectivity helpers
    void splitNode(BspNode *node, int remaining_depth) const;
    void carveRooms(BspNode *node, std::vector<MapCell> &grid, std::vector<RoomBounds> &rooms, const MapTheme &theme) const;
    bool findRoom(const BspNode *node, RoomBounds &out_room) const;
    void carveCorridor(std::vector<MapCell> &grid, int start_x, int start_z, int end_x, int end_z, const MapTheme &theme) const;
    void connectRooms(const BspNode *node, std::vector<MapCell> &grid, const MapTheme &theme) const;
    void floodFill(const std::vector<MapCell> &grid, int start_x, int start_z, std::vector<uint8_t> &visited) const;
    void ensureConnectivity(std::vector<MapCell> &grid, const MapTheme &theme) const;
    void sealOuterBorders(std::vector<MapCell> &grid, const MapTheme &theme) const;

    // private section decoration helpers
    void applyRoomSections(std::vector<MapCell> &grid, const std::vector<RoomBounds> &rooms, const MapTheme &theme) const;
    void carveAtriumHallways(std::vector<MapCell> &grid, const MapTheme &theme) const;
    void placeRampsAroundElevated(std::vector<MapCell> &grid, const MapTheme &theme) const;
    void placePitHolesAndWater(std::vector<MapCell> &grid, const std::vector<RoomBounds> &rooms, const MapTheme &theme) const;
    void ensureCeilingHeadroom(std::vector<MapCell> &grid, const MapTheme &theme) const;
    void placePillars(const std::vector<MapCell> &grid, const std::vector<RoomBounds> &rooms, const MapTheme &theme, PropManager &prop_manager) const;
    void placeMiniLights(const std::vector<MapCell> &grid, const std::vector<RoomBounds> &rooms, const MapTheme &theme, LightManager &light_manager) const;
    void placeExitPortal(std::vector<MapCell> &grid) const;

public:
    // generation entry point
    void generate(
        std::vector<MapCell> &grid,
        const MapTheme &theme,
        LightManager &light_manager,
        PropManager &prop_manager
    ) const;
};
