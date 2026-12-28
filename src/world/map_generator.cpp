#include "world/map_generator.h"

#include "rendering/light_manager.h"
#include "world/prop_manager.h"

// generation entry point

// void MapGenerator::generate(...) const
// └── builds a connected multi-height map with sections, ramps, lights, props, and an exit
void MapGenerator::generate(
    MapCell grid[map_height][map_width],
    const MapTheme &theme,
    LightManager &light_manager,
    PropManager &prop_manager
) const {
    light_manager.clear();
    prop_manager.clear();

    // initialize every cell as a solid wall with base ceiling height
    for (int cell_z = 0; cell_z < map_height; cell_z++) {
        for (int cell_x = 0; cell_x < map_width; cell_x++) {
            grid[cell_z][cell_x] = {CellType::wall, 0.0f, theme.base_ceiling_height, 0};
        }
    }

    // build bsp tree inside the outer 1-cell border
    std::vector<RoomBounds> rooms;
    BspNode *root_node = new BspNode(1, 1, map_width - 2, map_height - 2);
    splitNode(root_node, bsp_split_depth);
    carveRooms(root_node, grid, rooms, theme);
    connectRooms(root_node, grid, theme);
    delete root_node;

    // seal edges and connect any isolated floor pockets back to spawn
    sealOuterBorders(grid, theme);
    ensureConnectivity(grid, theme);
    sealOuterBorders(grid, theme);

    // turn rooms into tall column halls and stepped elevated sections with smooth ramps
    applyRoomSections(grid, rooms, theme, prop_manager);
    if (theme.has_stepped_levels) {
        placeRampsAroundElevated(grid, theme);
    }

    // place glowing fluorescent mini-lights and a distant exit portal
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
    MapCell grid[map_height][map_width],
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
            grid[cell_z][cell_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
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
void MapGenerator::carveCorridor(MapCell grid[map_height][map_width], int start_x, int start_z, int end_x, int end_z, const MapTheme &theme) const {
    if (std::rand() % 2 == 0) {
        int min_x = std::min(start_x, end_x);
        int max_x = std::max(start_x, end_x);
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            grid[start_z][cell_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
            if (start_z + 1 < map_height - 1) {
                grid[start_z + 1][cell_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
            }
        }
        int min_z = std::min(start_z, end_z);
        int max_z = std::max(start_z, end_z);
        for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
            grid[cell_z][end_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
            if (end_x + 1 < map_width - 1) {
                grid[cell_z][end_x + 1] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
            }
        }
    } else {
        int min_z = std::min(start_z, end_z);
        int max_z = std::max(start_z, end_z);
        for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
            grid[cell_z][start_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
            if (start_x + 1 < map_width - 1) {
                grid[cell_z][start_x + 1] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
            }
        }
        int min_x = std::min(start_x, end_x);
        int max_x = std::max(start_x, end_x);
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            grid[end_z][cell_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
            if (end_z + 1 < map_height - 1) {
                grid[end_z + 1][cell_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
            }
        }
    }
}

// void MapGenerator::connectRooms(...) const
// └── recursively links sibling rooms with corridors
void MapGenerator::connectRooms(const BspNode *node, MapCell grid[map_height][map_width], const MapTheme &theme) const {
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
// └── marks all walkable cells reachable from (start_x, start_z) using bfs
void MapGenerator::floodFill(const MapCell grid[map_height][map_width], int start_x, int start_z, bool visited[map_height][map_width]) const {
    std::vector<int> queue_x;
    std::vector<int> queue_z;
    queue_x.reserve(map_width * map_height);
    queue_z.reserve(map_width * map_height);

    queue_x.push_back(start_x);
    queue_z.push_back(start_z);
    visited[start_z][start_x] = true;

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
            if (grid[next_z][next_x].type == CellType::wall || visited[next_z][next_x]) {
                continue;
            }

            visited[next_z][next_x] = true;
            queue_x.push_back(next_x);
            queue_z.push_back(next_z);
        }
    }
}

// void MapGenerator::ensureConnectivity(...) const
// └── guarantees every open floor cell is reachable from the spawn corner room
void MapGenerator::ensureConnectivity(MapCell grid[map_height][map_width], const MapTheme &theme) const {
    grid[1][1] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
    grid[1][2] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
    grid[2][1] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
    grid[2][2] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};

    for (int pass = 0; pass < map_width * map_height; pass++) {
        bool visited[map_height][map_width] = {};
        floodFill(grid, 1, 1, visited);

        int isolated_x = -1;
        int isolated_z = -1;
        for (int cell_z = 1; cell_z < map_height - 1 && isolated_x < 0; cell_z++) {
            for (int cell_x = 1; cell_x < map_width - 1 && isolated_x < 0; cell_x++) {
                if (grid[cell_z][cell_x].type != CellType::wall && !visited[cell_z][cell_x]) {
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
                if (!visited[cell_z][cell_x]) {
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
            grid[isolated_z][cell_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
        }
        int min_z = std::min(isolated_z, closest_z);
        int max_z = std::max(isolated_z, closest_z);
        for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
            grid[cell_z][closest_x] = {CellType::floor, 0.0f, theme.base_ceiling_height, 0};
        }
    }
}

// void MapGenerator::sealOuterBorders(...) const
// └── keeps the outer ring solid so players and enemies cannot leave bounds
void MapGenerator::sealOuterBorders(MapCell grid[map_height][map_width], const MapTheme &theme) const {
    for (int cell_x = 0; cell_x < map_width; cell_x++) {
        grid[0][cell_x] = {CellType::wall, 0.0f, theme.base_ceiling_height, 0};
        grid[map_height - 1][cell_x] = {CellType::wall, 0.0f, theme.base_ceiling_height, 0};
    }
    for (int cell_z = 0; cell_z < map_height; cell_z++) {
        grid[cell_z][0] = {CellType::wall, 0.0f, theme.base_ceiling_height, 0};
        grid[cell_z][map_width - 1] = {CellType::wall, 0.0f, theme.base_ceiling_height, 0};
    }
}

// private section decoration helpers

// void MapGenerator::applyRoomSections(...) const
// └── assigns tall column halls and stepped elevated rooms with office pillars
void MapGenerator::applyRoomSections(
    MapCell grid[map_height][map_width],
    const std::vector<RoomBounds> &rooms,
    const MapTheme &theme,
    PropManager &prop_manager
) const {
    for (size_t index = 0; index < rooms.size(); index++) {
        const RoomBounds &room = rooms[index];
        // avoid raising the floor right on top of the spawn corner
        bool near_spawn = room.origin_x <= 3 && room.origin_z <= 3;
        bool is_large = room.width >= 5 && room.height >= 5;
        bool make_elevated = theme.has_stepped_levels && !near_spawn && is_large && (index % 3 == 1);
        bool make_tall_hall = !make_elevated && is_large;

        float target_floor = make_elevated ? theme.upper_floor_height : 0.0f;
        float target_ceiling = (make_elevated || make_tall_hall) ? theme.tall_ceiling_height : theme.base_ceiling_height;
        int section_id = make_elevated ? 2 : (make_tall_hall ? 1 : 0);

        // apply heights inside the room (keeping 1-cell border clear on elevated rooms for ramps)
        int inset = make_elevated ? 1 : 0;
        for (int cell_z = room.origin_z + inset; cell_z < room.origin_z + room.height - inset; cell_z++) {
            for (int cell_x = room.origin_x + inset; cell_x < room.origin_x + room.width - inset; cell_x++) {
                grid[cell_z][cell_x].floor_height = target_floor;
                grid[cell_z][cell_x].ceiling_height = target_ceiling;
                grid[cell_z][cell_x].section_id = section_id;
            }
        }

        // place interior office pillars inside large tall halls
        if (theme.has_pillars && make_tall_hall) {
            for (int cell_z = room.origin_z + 1; cell_z < room.origin_z + room.height - 1; cell_z += 3) {
                for (int cell_x = room.origin_x + 1; cell_x < room.origin_x + room.width - 1; cell_x += 3) {
                    // never drop a pillar inside the 2x2 spawn area
                    if (cell_x <= 2 && cell_z <= 2) {
                        continue;
                    }
                    WorldProp pillar{};
                    pillar.type = (theme.theme_id == 1) ? PropType::garage_pillar : PropType::office_pillar;
                    pillar.pos_x = (static_cast<float>(cell_x) + 0.5f) * cell_size;
                    pillar.pos_y = grid[cell_z][cell_x].floor_height;
                    pillar.pos_z = (static_cast<float>(cell_z) + 0.5f) * cell_size;
                    pillar.height = grid[cell_z][cell_x].ceiling_height - pillar.pos_y;
                    pillar.radius = (theme.theme_id == 1) ? 0.48f : 0.42f;
                    pillar.rotation_y = 0.0f;
                    prop_manager.addProp(pillar);
                }
            }
        }
    }
}

// void MapGenerator::placeRampsAroundElevated(...) const
// └── places ramps on the walkable border of elevated rooms so players can always climb up
void MapGenerator::placeRampsAroundElevated(MapCell grid[map_height][map_width], const MapTheme &theme) const {
    for (int cell_z = 1; cell_z < map_height - 1; cell_z++) {
        for (int cell_x = 1; cell_x < map_width - 1; cell_x++) {
            MapCell &cell = grid[cell_z][cell_x];
            if (cell.type != CellType::floor || cell.floor_height > 0.05f || cell.section_id == 2) {
                continue;
            }

            // place a directional ramp whenever this low border cell meets an elevated room
            bool high_north = grid[cell_z - 1][cell_x].section_id == 2 && grid[cell_z - 1][cell_x].floor_height > 0.5f;
            bool high_south = grid[cell_z + 1][cell_x].section_id == 2 && grid[cell_z + 1][cell_x].floor_height > 0.5f;
            bool high_east = grid[cell_z][cell_x + 1].section_id == 2 && grid[cell_z][cell_x + 1].floor_height > 0.5f;
            bool high_west = grid[cell_z][cell_x - 1].section_id == 2 && grid[cell_z][cell_x - 1].floor_height > 0.5f;

            int adjacent_high_count = (high_north ? 1 : 0) + (high_south ? 1 : 0) + (high_east ? 1 : 0) + (high_west ? 1 : 0);
            if (adjacent_high_count != 1) {
                continue;
            }

            if (high_north) {
                cell.type = CellType::ramp_north;
                cell.ceiling_height = theme.tall_ceiling_height;
            } else if (high_south) {
                cell.type = CellType::ramp_south;
                cell.ceiling_height = theme.tall_ceiling_height;
            } else if (high_east) {
                cell.type = CellType::ramp_east;
                cell.ceiling_height = theme.tall_ceiling_height;
            } else if (high_west) {
                cell.type = CellType::ramp_west;
                cell.ceiling_height = theme.tall_ceiling_height;
            }
        }
    }
}

// void MapGenerator::placeMiniLights(...) const
// └── places glowing fluorescent ceiling lights across rooms and corridors
void MapGenerator::placeMiniLights(
    const MapCell grid[map_height][map_width],
    const std::vector<RoomBounds> &rooms,
    const MapTheme &theme,
    LightManager &light_manager
) const {
    int spacing = std::max(3, theme.mini_light_spacing);
    int light_index = 0;

    // add at least one ceiling panel near the center of every carved room
    for (const RoomBounds &room : rooms) {
        int center_x = room.centerX();
        int center_z = room.centerZ();
        if (grid[center_z][center_x].type == CellType::wall) {
            continue;
        }
        MiniLight light{};
        light.pos_x = (static_cast<float>(center_x) + 0.5f) * cell_size;
        light.pos_y = grid[center_z][center_x].ceiling_height;
        light.pos_z = (static_cast<float>(center_z) + 0.5f) * cell_size;
        light.color_r = theme.mini_light_color[0];
        light.color_g = theme.mini_light_color[1];
        light.color_b = theme.mini_light_color[2];
        light.range = theme.mini_light_range;
        light.flicker_phase = static_cast<float>(light_index) * 1.37f;
        light.flicker_speed = 6.0f + static_cast<float>(light_index % 4) * 1.8f;
        light.is_flickering = (light_index % 4 == 0);
        light.fixture_style = theme.fixture_style;
        light_manager.addLight(light);
        light_index++;
    }

    // sprinkle additional fluorescent panels evenly along corridors
    for (int cell_z = 2; cell_z < map_height - 2; cell_z += spacing) {
        for (int cell_x = 2; cell_x < map_width - 2; cell_x += spacing) {
            if (grid[cell_z][cell_x].type != CellType::floor) {
                continue;
            }
            MiniLight light{};
            light.pos_x = (static_cast<float>(cell_x) + 0.5f) * cell_size;
            light.pos_y = grid[cell_z][cell_x].ceiling_height;
            light.pos_z = (static_cast<float>(cell_z) + 0.5f) * cell_size;
            light.color_r = theme.mini_light_color[0];
            light.color_g = theme.mini_light_color[1];
            light.color_b = theme.mini_light_color[2];
            light.range = theme.mini_light_range;
            light.flicker_phase = static_cast<float>(light_index) * 0.91f;
            light.flicker_speed = 7.5f;
            light.is_flickering = (light_index % 5 == 0);
            light.fixture_style = theme.fixture_style;
            light_manager.addLight(light);
            light_index++;
        }
    }
}

// void MapGenerator::placeExitPortal(MapCell grid[map_height][map_width]) const
// └── places one glowing exit portal on the open floor tile farthest from spawn
void MapGenerator::placeExitPortal(MapCell grid[map_height][map_width]) const {
    int best_x = -1;
    int best_z = -1;
    int best_distance_squared = -1;

    for (int cell_z = 1; cell_z < map_height - 1; cell_z++) {
        for (int cell_x = 1; cell_x < map_width - 1; cell_x++) {
            if (grid[cell_z][cell_x].type != CellType::floor) {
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
        grid[best_z][best_x].type = CellType::exit_portal;
    }
}
