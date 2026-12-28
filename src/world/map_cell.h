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
    pit_hole,
    exit_portal
};

// stores type, floor/ramp/ceiling heights, and section id for one map tile
struct MapCell {
    // cell category (wall, floor, directional ramp, water, pit hole, or exit)
    CellType type;
    // world-space height of the walkable floor surface (low end for ramps)
    float floor_height;
    // high end height for directional ramps (matches floor_height on flat tiles)
    float ramp_target_height;
    // world-space height of the ceiling surface above this tile
    float ceiling_height;
    // logical section index (0 = corridor, 1 = tall hall, 2 = elevated wing, 3 = open atrium)
    int section_id;
    // walkable story index from 1 up to 10
    int floor_level;
    // number of stacked balcony stories visible overhead (0 = single-story, 2..10 = open atrium)
    int visible_upper_floors;
};
