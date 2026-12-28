#include "world/map_generator.h"

#include "rendering/light_manager.h"
#include "world/prop_manager.h"

// index helper

// size_t MapGenerator::cellIndex(int cell_x, int cell_z)
// └── converts grid coordinates into the flat heap vector index
size_t MapGenerator::cellIndex(int cell_x, int cell_z) {
    return static_cast<size_t>(cell_z * map_width + cell_x);
}

// generation entry point

// void MapGenerator::generate(...) const
// └── builds a massive connected 160x160 map with up to 10 floors and open atrium shafts
void MapGenerator::generate(
    std::vector<MapCell> &grid,
    const MapTheme &theme,
    LightManager &light_manager,
    PropManager &prop_manager
) const {
    light_manager.clear();
    prop_manager.clear();

    grid.assign(
        static_cast<size_t>(map_width * map_height),
        {CellType::wall, 0.0f, 0.0f, theme.base_ceiling_height, 0, 1, 0}
    );

    std::vector<RoomBounds> rooms;
    BspNode *root_node = new BspNode(1, 1, map_width - 2, map_height - 2);
    splitNode(root_node, bsp_split_depth);
    carveRooms(root_node, grid, rooms, theme);
    connectRooms(root_node, grid, theme);
    delete root_node;

    sealOuterBorders(grid, theme);
    ensureConnectivity(grid, theme);
    sealOuterBorders(grid, theme);

    // assign ground rooms, elevated wings up to floor 10, and open multi-story atriums
    applyRoomSections(grid, rooms, theme);

    // open up selected corridor stretches so players can look up and see floors above hallways
    carveAtriumHallways(grid, theme);

    // carve interior pit holes and flat sunken water pools (mutually exclusive per room)
    if (theme.has_pit_holes || theme.has_water_pools) {
        placePitHolesAndWater(grid, rooms, theme);
    }

    // smooth corridor slopes between floors and place directional ramps without touching water/pits
    if (theme.has_stepped_levels) {
        placeRampsAroundElevated(grid, theme);
    }

    // ensure connectivity after pits are carved (only carves walls, never existing rooms)
    ensureConnectivity(grid, theme);
    sealOuterBorders(grid, theme);

    // guarantee generous ceiling headroom everywhere so the player's head never clips the roof
    ensureCeilingHeadroom(grid, theme);

    // place pillars last so they never clip inside water pools, pits, or ramps
    placePillars(grid, rooms, theme, prop_manager);

    placeMiniLights(grid, rooms, theme, light_manager);
    placeExitPortal(grid);
}

// private bsp and connectivity helpers

// void MapGenerator::splitNode(BspNode *node, int remaining_depth) const
// └── recursively splits a bsp region horizontally or vertically
void MapGenerator::splitNode(BspNode *node, int remaining_depth) const {
    if (!node || remaining_depth <= 0) {
        return;
    }

    bool can_split_horizontal = node->getHeight() >= minimum_region_size * 2;
    bool can_split_vertical = node->getWidth() >= minimum_region_size * 2;
    if (!can_split_horizontal && !can_split_vertical) {
        return;
    }

    bool split_horizontal = can_split_horizontal && can_split_vertical
        ? (std::rand() % 2 == 0)
        : can_split_horizontal;

    BspNode *left_node = nullptr;
    BspNode *right_node = nullptr;

    if (split_horizontal) {
        int max_offset = node->getHeight() - minimum_region_size * 2 + 1;
        int split_height = minimum_region_size + std::rand() % max_offset;
        left_node = new BspNode(node->getOriginX(), node->getOriginZ(), node->getWidth(), split_height);
        right_node = new BspNode(node->getOriginX(), node->getOriginZ() + split_height, node->getWidth(), node->getHeight() - split_height);
    } else {
        int max_offset = node->getWidth() - minimum_region_size * 2 + 1;
        int split_width = minimum_region_size + std::rand() % max_offset;
        left_node = new BspNode(node->getOriginX(), node->getOriginZ(), split_width, node->getHeight());
        right_node = new BspNode(node->getOriginX() + split_width, node->getOriginZ(), node->getWidth() - split_width, node->getHeight());
    }

    node->setChildren(left_node, right_node);
    splitNode(left_node, remaining_depth - 1);
    splitNode(right_node, remaining_depth - 1);
}

// void MapGenerator::carveRooms(...) const
// └── carves a rectangular floor room inside each leaf partition and records its bounds
void MapGenerator::carveRooms(
    BspNode *node,
    std::vector<MapCell> &grid,
    std::vector<RoomBounds> &rooms,
    const MapTheme &theme
) const {
    if (!node) {
        return;
    }

    if (node->getLeftChild() || node->getRightChild()) {
        carveRooms(node->getLeftChild(), grid, rooms, theme);
        carveRooms(node->getRightChild(), grid, rooms, theme);
        return;
    }

    int max_width = node->getWidth() - 2;
    int max_height = node->getHeight() - 2;
    if (max_width < minimum_room_size || max_height < minimum_room_size) {
        return;
    }

    int room_width = minimum_room_size + std::rand() % (max_width - minimum_room_size + 1);
    int room_height = minimum_room_size + std::rand() % (max_height - minimum_room_size + 1);

    int offset_x_range = node->getWidth() - room_width - 1;
    int offset_z_range = node->getHeight() - room_height - 1;
    int room_x = node->getOriginX() + 1 + (offset_x_range > 0 ? std::rand() % offset_x_range : 0);
    int room_z = node->getOriginZ() + 1 + (offset_z_range > 0 ? std::rand() % offset_z_range : 0);

    room_x = std::max(1, std::min(room_x, map_width - room_width - 1));
    room_z = std::max(1, std::min(room_z, map_height - room_height - 1));
    room_width = std::min(room_width, map_width - room_x - 1);
    room_height = std::min(room_height, map_height - room_z - 1);

    for (int cell_z = room_z; cell_z < room_z + room_height; cell_z++) {
        for (int cell_x = room_x; cell_x < room_x + room_width; cell_x++) {
            grid[cellIndex(cell_x, cell_z)] = {CellType::floor, 0.0f, 0.0f, theme.base_ceiling_height, 0, 1, 0};
        }
    }

    RoomBounds bounds{room_x, room_z, room_width, room_height};
    node->setRoomBounds(bounds);
    rooms.push_back(bounds);
}

// bool MapGenerator::findRoom(const BspNode *node, RoomBounds &out_room) const
// └── safely returns a room from the subtree without dereferencing null leaves
bool MapGenerator::findRoom(const BspNode *node, RoomBounds &out_room) const {
    if (!node) {
        return false;
    }

    if (node->hasRoom()) {
        out_room = node->getRoomBounds();
        return true;
    }

    RoomBounds left_room{0, 0, 0, 0};
    RoomBounds right_room{0, 0, 0, 0};
    bool found_left = findRoom(node->getLeftChild(), left_room);
    bool found_right = findRoom(node->getRightChild(), right_room);

    if (found_left && found_right) {
        out_room = (std::rand() % 2 == 0) ? left_room : right_room;
        return true;
    }
    if (found_left) {
        out_room = left_room;
        return true;
    }
    if (found_right) {
        out_room = right_room;
        return true;
    }
    return false;
}

// void MapGenerator::carveCorridor(...) const
// └── carves a 2-cell wide l-shaped corridor between two room centers
void MapGenerator::carveCorridor(std::vector<MapCell> &grid, int start_x, int start_z, int end_x, int end_z, const MapTheme &theme) const {
    MapCell corridor_tile{CellType::floor, 0.0f, 0.0f, theme.base_ceiling_height, 0, 1, 0};

    if (std::rand() % 2 == 0) {
        int min_x = std::min(start_x, end_x);
        int max_x = std::max(start_x, end_x);
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            grid[cellIndex(cell_x, start_z)] = corridor_tile;
            if (start_z + 1 < map_height - 1) {
                grid[cellIndex(cell_x, start_z + 1)] = corridor_tile;
            }
        }
        int min_z = std::min(start_z, end_z);
        int max_z = std::max(start_z, end_z);
        for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
            grid[cellIndex(end_x, cell_z)] = corridor_tile;
            if (end_x + 1 < map_width - 1) {
                grid[cellIndex(end_x + 1, cell_z)] = corridor_tile;
            }
        }
    } else {
        int min_z = std::min(start_z, end_z);
        int max_z = std::max(start_z, end_z);
        for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
            grid[cellIndex(start_x, cell_z)] = corridor_tile;
            if (start_x + 1 < map_width - 1) {
                grid[cellIndex(start_x + 1, cell_z)] = corridor_tile;
            }
        }
        int min_x = std::min(start_x, end_x);
        int max_x = std::max(start_x, end_x);
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            grid[cellIndex(cell_x, end_z)] = corridor_tile;
            if (end_z + 1 < map_height - 1) {
                grid[cellIndex(cell_x, end_z + 1)] = corridor_tile;
            }
        }
    }
}

// void MapGenerator::connectRooms(...) const
// └── recursively links sibling rooms with corridors
void MapGenerator::connectRooms(const BspNode *node, std::vector<MapCell> &grid, const MapTheme &theme) const {
    if (!node || !node->getLeftChild() || !node->getRightChild()) {
        return;
    }

    connectRooms(node->getLeftChild(), grid, theme);
    connectRooms(node->getRightChild(), grid, theme);

    RoomBounds left_room{0, 0, 0, 0};
    RoomBounds right_room{0, 0, 0, 0};
    if (findRoom(node->getLeftChild(), left_room) && findRoom(node->getRightChild(), right_room)) {
        carveCorridor(grid, left_room.centerX(), left_room.centerZ(), right_room.centerX(), right_room.centerZ(), theme);
    }
}

// void MapGenerator::floodFill(...) const
// └── marks all safely walkable cells reachable from spawn (treating walls and pits as blocked)
void MapGenerator::floodFill(const std::vector<MapCell> &grid, int start_x, int start_z, std::vector<uint8_t> &visited) const {
    std::vector<int> queue_x;
    std::vector<int> queue_z;
    queue_x.reserve(static_cast<size_t>(map_width * map_height / 2));
    queue_z.reserve(static_cast<size_t>(map_width * map_height / 2));

    queue_x.push_back(start_x);
    queue_z.push_back(start_z);
    visited[cellIndex(start_x, start_z)] = 1;

    const int step_x[4] = {1, -1, 0, 0};
    const int step_z[4] = {0, 0, 1, -1};

    size_t head_index = 0;
    while (head_index < queue_x.size()) {
        int current_x = queue_x[head_index];
        int current_z = queue_z[head_index];
        head_index++;

        for (int direction = 0; direction < 4; direction++) {
            int next_x = current_x + step_x[direction];
            int next_z = current_z + step_z[direction];

            if (next_x < 0 || next_x >= map_width || next_z < 0 || next_z >= map_height) {
                continue;
            }
            size_t next_idx = cellIndex(next_x, next_z);
            CellType next_type = grid[next_idx].type;
            if (next_type == CellType::wall || next_type == CellType::pit_hole || visited[next_idx]) {
                continue;
            }

            visited[next_idx] = 1;
            queue_x.push_back(next_x);
            queue_z.push_back(next_z);
        }
    }
}

// void MapGenerator::ensureConnectivity(...) const
// └── guarantees every non-pit walkable tile is reachable from the spawn corner room
void MapGenerator::ensureConnectivity(std::vector<MapCell> &grid, const MapTheme &theme) const {
    MapCell spawn_tile{CellType::floor, 0.0f, 0.0f, theme.base_ceiling_height, 0, 1, 0};
    grid[cellIndex(1, 1)] = spawn_tile;
    grid[cellIndex(2, 1)] = spawn_tile;
    grid[cellIndex(1, 2)] = spawn_tile;
    grid[cellIndex(2, 2)] = spawn_tile;

    std::vector<uint8_t> visited(static_cast<size_t>(map_width * map_height), 0);

    for (int pass = 0; pass < 64; pass++) {
        std::fill(visited.begin(), visited.end(), 0);
        floodFill(grid, 1, 1, visited);

        int isolated_x = -1;
        int isolated_z = -1;
        for (int cell_z = 1; cell_z < map_height - 1 && isolated_x < 0; cell_z++) {
            for (int cell_x = 1; cell_x < map_width - 1 && isolated_x < 0; cell_x++) {
                size_t idx = cellIndex(cell_x, cell_z);
                CellType cell_type = grid[idx].type;
                if (cell_type != CellType::wall && cell_type != CellType::pit_hole && !visited[idx]) {
                    isolated_x = cell_x;
                    isolated_z = cell_z;
                }
            }
        }

        if (isolated_x < 0) {
            break;
        }

        int closest_x = 1;
        int closest_z = 1;
        int closest_distance_squared = map_width * map_width + map_height * map_height;
        for (int cell_z = 1; cell_z < map_height - 1; cell_z++) {
            for (int cell_x = 1; cell_x < map_width - 1; cell_x++) {
                if (!visited[cellIndex(cell_x, cell_z)]) {
                    continue;
                }
                int delta_x = cell_x - isolated_x;
                int delta_z = cell_z - isolated_z;
                int distance_squared = delta_x * delta_x + delta_z * delta_z;
                if (distance_squared < closest_distance_squared) {
                    closest_distance_squared = distance_squared;
                    closest_x = cell_x;
                    closest_z = cell_z;
                }
            }
        }

        int min_x = std::min(isolated_x, closest_x);
        int max_x = std::max(isolated_x, closest_x);
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            MapCell &cell = grid[cellIndex(cell_x, isolated_z)];
            // only carve through solid walls so elevated rooms and pools never get cut with trenches
            if (cell.type == CellType::wall) {
                cell = spawn_tile;
            }
        }
        int min_z = std::min(isolated_z, closest_z);
        int max_z = std::max(isolated_z, closest_z);
        for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
            MapCell &cell = grid[cellIndex(closest_x, cell_z)];
            if (cell.type == CellType::wall) {
                cell = spawn_tile;
            }
        }
    }
}

// void MapGenerator::sealOuterBorders(...) const
// └── keeps the outer ring solid so players and enemies cannot leave bounds
void MapGenerator::sealOuterBorders(std::vector<MapCell> &grid, const MapTheme &theme) const {
    MapCell wall_tile{CellType::wall, 0.0f, 0.0f, theme.base_ceiling_height, 0, 1, 0};
    for (int cell_x = 0; cell_x < map_width; cell_x++) {
        grid[cellIndex(cell_x, 0)] = wall_tile;
        grid[cellIndex(cell_x, map_height - 1)] = wall_tile;
    }
    for (int cell_z = 0; cell_z < map_height; cell_z++) {
        grid[cellIndex(0, cell_z)] = wall_tile;
        grid[cellIndex(map_width - 1, cell_z)] = wall_tile;
    }
}

// private section decoration helpers

// void MapGenerator::applyRoomSections(...) const
// └── selectively assigns floor 1, spatially graded elevated wings (up to floor 10), and atriums
void MapGenerator::applyRoomSections(
    std::vector<MapCell> &grid,
    const std::vector<RoomBounds> &rooms,
    const MapTheme &theme
) const {
    int max_tiers = std::max(2, std::min(theme.max_floor_tiers, max_story_floors));
    bool placed_ten_story_atrium = false;
    bool placed_near_spawn_atrium = false;
    // gentle vertical rise per walkable floor level so ramps stay natural across corridors
    const float story_step = 1.15f;

    float min_room_ceiling = std::max(theme.base_ceiling_height, 3.8f);
    for (size_t index = 0; index < rooms.size(); index++) {
        const RoomBounds &room = rooms[index];
        bool near_spawn = room.origin_x <= 12 && room.origin_z <= 12;
        bool is_large = room.width >= 7 && room.height >= 7;

        int floor_level = 1;
        int visible_upper_floors = 0;
        float target_floor = 0.0f;
        float target_ceiling = min_room_ceiling;
        int section_id = 0;

        // make one large room near spawn a dramatic 10-story open atrium right away
        if (!placed_near_spawn_atrium && is_large && room.origin_x < 45 && room.origin_z < 45 && !near_spawn) {
            floor_level = 1;
            visible_upper_floors = max_tiers;
            target_floor = 0.0f;
            target_ceiling = static_cast<float>(visible_upper_floors) * story_height;
            section_id = 3;
            placed_near_spawn_atrium = true;
            placed_ten_story_atrium = true;
        } else if (!near_spawn) {
            // grade elevated floor levels smoothly based on distance from spawn so neighbors don't cliff
            float dist_ratio = static_cast<float>(room.centerX() + room.centerZ())
                / static_cast<float>(map_width + map_height);
            int max_local_level = std::max(2, std::min(max_tiers, 2 + static_cast<int>(dist_ratio * static_cast<float>(max_tiers - 1))));

            int roll = static_cast<int>((index * 37 + std::rand()) % 100);
            if (is_large && roll < 30) {
                // open multi-story atrium showing 4 to 10 stacked floors overhead
                visible_upper_floors = 4 + (std::rand() % (max_tiers - 3));
                if (!placed_ten_story_atrium) {
                    visible_upper_floors = max_tiers;
                    placed_ten_story_atrium = true;
                }
                floor_level = 1 + (std::rand() % std::min(3, max_local_level));
                target_floor = static_cast<float>(floor_level - 1) * story_step;
                target_ceiling = target_floor + static_cast<float>(visible_upper_floors) * story_height;
                section_id = 3;
            } else if (theme.has_stepped_levels && roll < 65) {
                // elevated wing climbing naturally from floor 2 toward floor 10 further into the map
                floor_level = 2 + (std::rand() % (max_local_level - 1));
                target_floor = static_cast<float>(floor_level - 1) * story_step;
                target_ceiling = target_floor + (is_large ? theme.tall_ceiling_height : theme.base_ceiling_height);
                section_id = 2;
            } else if (theme.has_ground_elevation && roll < 82) {
                // subtle ground elevation step on floor 1
                floor_level = 1;
                target_floor = 0.25f + static_cast<float>(index % 2) * 0.16f;
                target_ceiling = is_large ? theme.tall_ceiling_height : theme.base_ceiling_height;
                section_id = 1;
            } else if (is_large) {
                // tall single-floor hall
                floor_level = 1;
                target_floor = 0.0f;
                target_ceiling = theme.tall_ceiling_height;
                section_id = 1;
            }
        }

        int inset = (section_id == 2 && room.width >= 7 && room.height >= 7) ? 1 : 0;
        for (int cell_z = room.origin_z + inset; cell_z < room.origin_z + room.height - inset; cell_z++) {
            for (int cell_x = room.origin_x + inset; cell_x < room.origin_x + room.width - inset; cell_x++) {
                MapCell &cell = grid[cellIndex(cell_x, cell_z)];
                cell.floor_height = target_floor;
                cell.ramp_target_height = target_floor;
                cell.ceiling_height = target_ceiling;
                cell.section_id = section_id;
                cell.floor_level = floor_level;
                cell.visible_upper_floors = visible_upper_floors;
            }
        }
    }

    // fallback: guarantee at least one 10-story open atrium in every generated map
    if (!placed_ten_story_atrium) {
        for (const RoomBounds &room : rooms) {
            bool near_spawn = room.origin_x <= 6 && room.origin_z <= 6;
            if (!near_spawn && room.width >= 5 && room.height >= 5) {
                for (int cell_z = room.origin_z; cell_z < room.origin_z + room.height; cell_z++) {
                    for (int cell_x = room.origin_x; cell_x < room.origin_x + room.width; cell_x++) {
                        MapCell &cell = grid[cellIndex(cell_x, cell_z)];
                        cell.floor_level = 1;
                        cell.floor_height = 0.0f;
                        cell.ramp_target_height = 0.0f;
                        cell.visible_upper_floors = max_tiers;
                        cell.ceiling_height = static_cast<float>(max_tiers) * story_height;
                        cell.section_id = 3;
                    }
                }
                break;
            }
        }
    }
}

// void MapGenerator::carveAtriumHallways(...) const
// └── turns selected straight corridor stretches into towering multi-story atrium hallways
void MapGenerator::carveAtriumHallways(std::vector<MapCell> &grid, const MapTheme &theme) const {
    int max_tiers = std::max(2, std::min(theme.max_floor_tiers, max_story_floors));

    // scan horizontal corridor runs
    for (int cell_z = 2; cell_z < map_height - 2; cell_z += 2) {
        int run_start = -1;
        for (int cell_x = 2; cell_x < map_width - 1; cell_x++) {
            const MapCell &cell = grid[cellIndex(cell_x, cell_z)];
            bool is_corridor = (cell.type == CellType::floor && cell.section_id == 0 && cell.visible_upper_floors == 0);
            if (is_corridor && run_start < 0) {
                run_start = cell_x;
            } else if (!is_corridor && run_start >= 0) {
                int run_length = cell_x - run_start;
                if (run_length >= 5 && ((run_start + cell_z * 13) % 4 == 0)) {
                    int upper_floors = 4 + ((run_start * 7 + cell_z * 3) % (max_tiers - 3));
                    for (int fill_x = run_start; fill_x < cell_x; fill_x++) {
                        for (int dz = 0; dz <= 1; dz++) {
                            if (cell_z + dz >= map_height - 1) {
                                continue;
                            }
                            MapCell &target = grid[cellIndex(fill_x, cell_z + dz)];
                            if (target.type == CellType::floor && target.section_id == 0) {
                                target.visible_upper_floors = upper_floors;
                                target.ceiling_height = std::max(
                                    target.ceiling_height,
                                    target.floor_height + static_cast<float>(upper_floors) * story_height
                                );
                            }
                        }
                    }
                }
                run_start = -1;
            }
        }
    }

    // scan vertical corridor runs
    for (int cell_x = 2; cell_x < map_width - 2; cell_x += 2) {
        int run_start = -1;
        for (int cell_z = 2; cell_z < map_height - 1; cell_z++) {
            const MapCell &cell = grid[cellIndex(cell_x, cell_z)];
            bool is_corridor = (cell.type == CellType::floor && cell.section_id == 0 && cell.visible_upper_floors == 0);
            if (is_corridor && run_start < 0) {
                run_start = cell_z;
            } else if (!is_corridor && run_start >= 0) {
                int run_length = cell_z - run_start;
                if (run_length >= 5 && ((run_start * 11 + cell_x) % 4 == 0)) {
                    int upper_floors = 4 + ((run_start * 5 + cell_x * 9) % (max_tiers - 3));
                    for (int fill_z = run_start; fill_z < cell_z; fill_z++) {
                        for (int dx = 0; dx <= 1; dx++) {
                            if (cell_x + dx >= map_width - 1) {
                                continue;
                            }
                            MapCell &target = grid[cellIndex(cell_x + dx, fill_z)];
                            if (target.type == CellType::floor && target.section_id == 0) {
                                target.visible_upper_floors = upper_floors;
                                target.ceiling_height = std::max(
                                    target.ceiling_height,
                                    target.floor_height + static_cast<float>(upper_floors) * story_height
                                );
                            }
                        }
                    }
                }
                run_start = -1;
            }
        }
    }
}

// void MapGenerator::placeRampsAroundElevated(...) const
// └── grades corridor heights smoothly between rooms and places directional ramps on steps
void MapGenerator::placeRampsAroundElevated(std::vector<MapCell> &grid, const MapTheme &theme) const {
    // pass 1: relax corridor heights toward adjacent open cells so slopes span gently across halls
    std::vector<float> next_heights(static_cast<size_t>(map_width * map_height), 0.0f);
    for (int pass = 0; pass < 32; pass++) {
        for (size_t idx = 0; idx < grid.size(); idx++) {
            next_heights[idx] = grid[idx].floor_height;
        }

        for (int cell_z = 1; cell_z < map_height - 1; cell_z++) {
            for (int cell_x = 1; cell_x < map_width - 1; cell_x++) {
                size_t idx = cellIndex(cell_x, cell_z);
                const MapCell &cell = grid[idx];
                if (cell.type != CellType::floor || cell.section_id != 0) {
                    continue;
                }
                if (cell_x <= 3 && cell_z <= 3) {
                    continue;
                }

                float height_sum = cell.floor_height;
                int sample_count = 1;
                const int step_x[4] = {1, -1, 0, 0};
                const int step_z[4] = {0, 0, 1, -1};
                for (int dir = 0; dir < 4; dir++) {
                    const MapCell &neighbor = grid[cellIndex(cell_x + step_x[dir], cell_z + step_z[dir])];
                    if (neighbor.type != CellType::wall && neighbor.type != CellType::pit_hole && neighbor.type != CellType::water) {
                        height_sum += neighbor.floor_height;
                        sample_count++;
                    }
                }
                next_heights[idx] = height_sum / static_cast<float>(sample_count);
            }
        }

        for (int cell_z = 1; cell_z < map_height - 1; cell_z++) {
            for (int cell_x = 1; cell_x < map_width - 1; cell_x++) {
                size_t idx = cellIndex(cell_x, cell_z);
                if (grid[idx].type == CellType::floor && grid[idx].section_id == 0) {
                    grid[idx].floor_height = next_heights[idx];
                    grid[idx].ramp_target_height = next_heights[idx];
                    float min_ceiling = next_heights[idx] + theme.base_ceiling_height;
                    if (grid[idx].ceiling_height < min_ceiling) {
                        grid[idx].ceiling_height = min_ceiling;
                    }
                }
            }
        }
    }

    // pass 2: convert steep walkable transitions into directional ramps (never touching water/pits)
    for (int cell_z = 1; cell_z < map_height - 1; cell_z++) {
        for (int cell_x = 1; cell_x < map_width - 1; cell_x++) {
            MapCell &cell = grid[cellIndex(cell_x, cell_z)];
            if (cell.type != CellType::floor || cell.section_id >= 2) {
                continue;
            }

            const MapCell &north = grid[cellIndex(cell_x, cell_z - 1)];
            const MapCell &south = grid[cellIndex(cell_x, cell_z + 1)];
            const MapCell &east = grid[cellIndex(cell_x + 1, cell_z)];
            const MapCell &west = grid[cellIndex(cell_x - 1, cell_z)];

            // keep ramps clear of water pool rims and pit edges
            if (north.type == CellType::water || north.type == CellType::pit_hole
                || south.type == CellType::water || south.type == CellType::pit_hole
                || east.type == CellType::water || east.type == CellType::pit_hole
                || west.type == CellType::water || west.type == CellType::pit_hole) {
                continue;
            }

            float north_h = (north.type != CellType::wall) ? north.floor_height : cell.floor_height;
            float south_h = (south.type != CellType::wall) ? south.floor_height : cell.floor_height;
            float east_h = (east.type != CellType::wall) ? east.floor_height : cell.floor_height;
            float west_h = (west.type != CellType::wall) ? west.floor_height : cell.floor_height;

            // skip twisted corner transitions where two perpendicular neighbors are both higher
            bool high_n = north_h - cell.floor_height > 0.38f;
            bool high_s = south_h - cell.floor_height > 0.38f;
            bool high_e = east_h - cell.floor_height > 0.38f;
            bool high_w = west_h - cell.floor_height > 0.38f;
            if ((high_n || high_s) && (high_e || high_w)) {
                continue;
            }

            float best_delta = 0.38f;
            CellType ramp_type = cell.type;
            float ramp_top = cell.floor_height;

            if (north_h - cell.floor_height > best_delta) {
                best_delta = north_h - cell.floor_height;
                ramp_type = CellType::ramp_north;
                ramp_top = north_h;
            }
            if (south_h - cell.floor_height > best_delta) {
                best_delta = south_h - cell.floor_height;
                ramp_type = CellType::ramp_south;
                ramp_top = south_h;
            }
            if (east_h - cell.floor_height > best_delta) {
                best_delta = east_h - cell.floor_height;
                ramp_type = CellType::ramp_east;
                ramp_top = east_h;
            }
            if (west_h - cell.floor_height > best_delta) {
                ramp_type = CellType::ramp_west;
                ramp_top = west_h;
            }

            if (ramp_type != cell.type) {
                // clamp extreme jumps while matching our 1.15f floor step so ramp tops meet ledges cleanly
                float clamped_top = std::min(ramp_top, cell.floor_height + 1.20f);
                cell.type = ramp_type;
                cell.ramp_target_height = clamped_top;
                cell.ceiling_height = std::max(cell.ceiling_height, clamped_top + theme.base_ceiling_height);
            }
        }
    }
}

// void MapGenerator::placePitHolesAndWater(...) const
// └── carves deadly interior floor holes and sunken water pools inside rooms only
void MapGenerator::placePitHolesAndWater(
    std::vector<MapCell> &grid,
    const std::vector<RoomBounds> &rooms,
    const MapTheme &theme
) const {
    int pit_count = 0;

    for (size_t index = 0; index < rooms.size(); index++) {
        const RoomBounds &room = rooms[index];
        bool near_spawn = room.origin_x <= 6 && room.origin_z <= 6;
        if (near_spawn || room.width < 5 || room.height < 5) {
            continue;
        }

        bool made_water_room = false;

        // carve interior sunken water pools inside flat rooms only (keeps pools uniform and clean)
        if (theme.has_water_pools && (index % 2 == 0)) {
            float ref_height = grid[cellIndex(room.centerX(), room.centerZ())].floor_height;
            bool room_is_flat = true;
            for (int cell_z = room.origin_z; cell_z < room.origin_z + room.height && room_is_flat; cell_z++) {
                for (int cell_x = room.origin_x; cell_x < room.origin_x + room.width && room_is_flat; cell_x++) {
                    const MapCell &check = grid[cellIndex(cell_x, cell_z)];
                    if (check.type != CellType::floor || std::fabs(check.floor_height - ref_height) > 0.05f) {
                        room_is_flat = false;
                    }
                }
            }

            if (room_is_flat) {
                for (int cell_z = room.origin_z + 1; cell_z < room.origin_z + room.height - 1; cell_z++) {
                    for (int cell_x = room.origin_x + 1; cell_x < room.origin_x + room.width - 1; cell_x++) {
                        MapCell &cell = grid[cellIndex(cell_x, cell_z)];
                        if (cell.type == CellType::floor && cell.section_id != 2) {
                            // sink water relative to the room floor so the player can always step back out
                            cell.type = CellType::water;
                            cell.floor_height = ref_height - 0.28f;
                            cell.ramp_target_height = cell.floor_height;
                            made_water_room = true;
                        }
                    }
                }
            }
        }

        // carve deadly pit holes inside dry large rooms only (never punch pits through water pools)
        if (!made_water_room && theme.has_pit_holes && room.width >= 6 && room.height >= 6 && (pit_count < 8 || index % 4 == 0)) {
            int center_x = room.centerX();
            int center_z = room.centerZ();
            int pit_size = (room.width >= 7 && room.height >= 7) ? 2 : 1;
            for (int dz = 0; dz < pit_size; dz++) {
                for (int dx = 0; dx < pit_size; dx++) {
                    int px = center_x + dx;
                    int pz = center_z + dz;
                    if (px > room.origin_x + 1 && px < room.origin_x + room.width - 2
                        && pz > room.origin_z + 1 && pz < room.origin_z + room.height - 2
                        && grid[cellIndex(px, pz)].type != CellType::wall) {
                        MapCell &cell = grid[cellIndex(px, pz)];
                        cell.type = CellType::pit_hole;
                        cell.floor_height = -10.0f;
                        cell.ramp_target_height = -10.0f;
                        pit_count++;
                    }
                }
            }
        }
    }

    // fallback: guarantee at least one pit hole on themes that enable pits
    if (theme.has_pit_holes && pit_count == 0) {
        for (const RoomBounds &room : rooms) {
            bool near_spawn = room.origin_x <= 6 && room.origin_z <= 6;
            if (!near_spawn && room.width >= 5 && room.height >= 5) {
                MapCell &cell = grid[cellIndex(room.centerX(), room.centerZ())];
                cell.type = CellType::pit_hole;
                cell.floor_height = -10.0f;
                cell.ramp_target_height = -10.0f;
                break;
            }
        }
    }
}

// void MapGenerator::ensureCeilingHeadroom(...) const
// └── guarantees every walkable tile has enough clearance above floor and ramp tops
void MapGenerator::ensureCeilingHeadroom(std::vector<MapCell> &grid, const MapTheme &theme) const {
    float min_headroom = std::max(theme.base_ceiling_height, 3.8f);
    for (MapCell &cell : grid) {
        if (cell.type == CellType::wall) {
            continue;
        }
        float highest_floor = std::max(cell.floor_height, cell.ramp_target_height);
        float required_ceiling = highest_floor + min_headroom;
        if (cell.ceiling_height < required_ceiling) {
            cell.ceiling_height = required_ceiling;
        }
    }
}

// void MapGenerator::placePillars(...) const
// └── places pillars after pools, pits, and ramps so columns never clip into water or holes
void MapGenerator::placePillars(
    const std::vector<MapCell> &grid,
    const std::vector<RoomBounds> &rooms,
    const MapTheme &theme,
    PropManager &prop_manager
) const {
    if (!theme.has_pillars) {
        return;
    }

    for (const RoomBounds &room : rooms) {
        bool is_large = room.width >= 7 && room.height >= 7;
        if (!is_large) {
            continue;
        }
        const MapCell &center_cell = grid[cellIndex(room.centerX(), room.centerZ())];
        if (center_cell.section_id != 1 && center_cell.section_id != 3) {
            continue;
        }

        for (int cell_z = room.origin_z + 2; cell_z < room.origin_z + room.height - 2; cell_z += 4) {
            for (int cell_x = room.origin_x + 2; cell_x < room.origin_x + room.width - 2; cell_x += 4) {
                if (cell_x <= 4 && cell_z <= 4) {
                    continue;
                }
                const MapCell &cell = grid[cellIndex(cell_x, cell_z)];
                if (cell.type != CellType::floor) {
                    continue;
                }
                // keep pillars clear of adjacent pit holes so they never float on rims
                if (grid[cellIndex(cell_x - 1, cell_z)].type == CellType::pit_hole
                    || grid[cellIndex(cell_x + 1, cell_z)].type == CellType::pit_hole
                    || grid[cellIndex(cell_x, cell_z - 1)].type == CellType::pit_hole
                    || grid[cellIndex(cell_x, cell_z + 1)].type == CellType::pit_hole) {
                    continue;
                }

                WorldProp pillar{};
                pillar.type = (theme.theme_id == 1) ? PropType::garage_pillar : PropType::office_pillar;
                pillar.pos_x = (static_cast<float>(cell_x) + 0.5f) * cell_size;
                pillar.pos_y = cell.floor_height;
                pillar.pos_z = (static_cast<float>(cell_z) + 0.5f) * cell_size;
                pillar.height = cell.ceiling_height - pillar.pos_y;
                pillar.radius = (theme.theme_id == 1) ? 0.48f : 0.42f;
                pillar.rotation_y = 0.0f;
                prop_manager.addProp(pillar);
            }
        }
    }
}

// void MapGenerator::placeMiniLights(...) const
// └── places glowing ceiling lights across rooms and sparsely along corridors
void MapGenerator::placeMiniLights(
    const std::vector<MapCell> &grid,
    const std::vector<RoomBounds> &rooms,
    const MapTheme &theme,
    LightManager &light_manager
) const {
    int spacing = std::max(6, theme.mini_light_spacing + 3);
    int light_index = 0;

    for (const RoomBounds &room : rooms) {
        int center_x = room.centerX();
        int center_z = room.centerZ();
        const MapCell &cell = grid[cellIndex(center_x, center_z)];
        if (cell.type == CellType::wall) {
            continue;
        }
        MiniLight light{};
        light.pos_x = (static_cast<float>(center_x) + 0.5f) * cell_size;
        // always attach lamp fixtures flush to the actual ceiling so none ever float
        light.pos_y = cell.ceiling_height;
        light.pos_z = (static_cast<float>(center_z) + 0.5f) * cell_size;
        light.color_r = theme.mini_light_color[0];
        light.color_g = theme.mini_light_color[1];
        light.color_b = theme.mini_light_color[2];
        // widen light reach in tall rooms so overhead ceiling panels still brighten the floor
        float extra_height = std::max(0.0f, (cell.ceiling_height - cell.floor_height) - theme.base_ceiling_height);
        light.range = theme.mini_light_range + extra_height * 0.7f;
        light.flicker_phase = static_cast<float>(light_index) * 1.37f;
        light.flicker_speed = 6.0f + static_cast<float>(light_index % 4) * 1.8f;
        light.is_flickering = (theme.theme_id != 2) && (light_index % 4 == 0);
        light.fixture_style = theme.fixture_style;
        light_manager.addLight(light);
        light_index++;
    }

    for (int cell_z = 2; cell_z < map_height - 2; cell_z += spacing) {
        for (int cell_x = 2; cell_x < map_width - 2; cell_x += spacing) {
            const MapCell &cell = grid[cellIndex(cell_x, cell_z)];
            if (cell.type != CellType::floor && cell.type != CellType::water) {
                continue;
            }
            MiniLight light{};
            light.pos_x = (static_cast<float>(cell_x) + 0.5f) * cell_size;
            light.pos_y = cell.ceiling_height;
            light.pos_z = (static_cast<float>(cell_z) + 0.5f) * cell_size;
            light.color_r = theme.mini_light_color[0];
            light.color_g = theme.mini_light_color[1];
            light.color_b = theme.mini_light_color[2];
            light.range = theme.mini_light_range;
            light.flicker_phase = static_cast<float>(light_index) * 0.91f;
            light.flicker_speed = 7.5f;
            light.is_flickering = (theme.theme_id != 2) && (light_index % 5 == 0);
            light.fixture_style = theme.fixture_style;
            light_manager.addLight(light);
            light_index++;
        }
    }
}

// void MapGenerator::placeExitPortal(std::vector<MapCell> &grid) const
// └── places one glowing exit portal on the open safe floor tile farthest from spawn
void MapGenerator::placeExitPortal(std::vector<MapCell> &grid) const {
    int best_x = -1;
    int best_z = -1;
    int best_distance_squared = -1;

    for (int cell_z = 1; cell_z < map_height - 1; cell_z++) {
        for (int cell_x = 1; cell_x < map_width - 1; cell_x++) {
            if (grid[cellIndex(cell_x, cell_z)].type != CellType::floor) {
                continue;
            }
            int delta_x = cell_x - 1;
            int delta_z = cell_z - 1;
            int distance_squared = delta_x * delta_x + delta_z * delta_z;
            if (distance_squared > best_distance_squared) {
                best_distance_squared = distance_squared;
                best_x = cell_x;
                best_z = cell_z;
            }
        }
    }

    if (best_x >= 0 && best_z >= 0) {
        grid[cellIndex(best_x, best_z)].type = CellType::exit_portal;
    }
}
