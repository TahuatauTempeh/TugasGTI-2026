#pragma once

// defines what kind of geometry and behavior lives in a map grid cell
enum class CellType {
    wall,
    floor,
    ramp_north,
    ramp_south,
    ramp_east,
    ramp_west,
    water,
    exit_portal
};

// stores type, floor/ceiling heights, and section id for one map tile
struct MapCell {
    // cell category (solid wall, walkable floor, directional ramp, water, or exit)
    CellType type;
    // world-space height of the walkable floor surface
    float floor_height;
    // world-space height of the ceiling surface above this tile
    float ceiling_height;
    // logical section index assigned by the map generator (0 = corridor, 1 = tall hall, 2 = elevated)
    int section_id;
};
