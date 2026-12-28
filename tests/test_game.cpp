#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <queue>
#include <set>
#include <utility>
#include <vector>

#include "core/game_config.h"
#include "core/input_state.h"
#include "entities/enemy.h"
#include "entities/enemy_manager.h"
#include "entities/lantern.h"
#include "entities/player.h"
#include "entities/weapon.h"
#include "rendering/light_manager.h"
#include "world/game_map.h"
#include "world/prop_manager.h"
#include "world/theme_registry.h"

// void testMapGenerationStress()
// └── tests 15 random seeds per theme for 160x160 size, reachability, multi-floor levels, and atriums
static void testMapGenerationStress() {
    assert(map_width == 160 && map_height == 160);

    ThemeRegistry registry;
    GameMap game_map;
    LightManager light_manager;
    PropManager prop_manager;

    for (int theme_index = 0; theme_index < registry.getThemeCount(); theme_index++) {
        const MapTheme &theme = registry.getTheme(theme_index);
        for (int seed = 1; seed <= 15; seed++) {
            std::srand(static_cast<unsigned int>(seed + theme_index * 1000));
            game_map.generate(theme, light_manager, prop_manager);

            // outer borders must all be solid walls
            for (int cell_x = 0; cell_x < map_width; cell_x++) {
                assert(game_map.isWall(cell_x, 0));
                assert(game_map.isWall(cell_x, map_height - 1));
            }
            for (int cell_z = 0; cell_z < map_height; cell_z++) {
                assert(game_map.isWall(0, cell_z));
                assert(game_map.isWall(map_width - 1, cell_z));
            }

            // spawn room (1,1)..(2,2) must always be open
            assert(!game_map.isWall(1, 1));
            assert(!game_map.isWall(2, 1));
            assert(!game_map.isWall(1, 2));
            assert(!game_map.isWall(2, 2));

            // must place mini lights, a single exit portal, and pit holes when enabled
            assert(light_manager.getLightCount() > 0);
            int exit_count = 0;
            int pit_count = 0;
            int max_atrium_floors = 0;
            std::set<int> floor_levels;

            // bfs from spawn must reach every safe non-pit walkable tile in the map
            std::vector<uint8_t> visited(static_cast<size_t>(map_width * map_height), 0);
            std::queue<std::pair<int, int>> queue;
            queue.push({1, 1});
            visited[1 * map_width + 1] = 1;

            const int step_x[4] = {1, -1, 0, 0};
            const int step_z[4] = {0, 0, 1, -1};
            int reachable_count = 1;

            while (!queue.empty()) {
                auto current = queue.front();
                queue.pop();
                for (int direction = 0; direction < 4; direction++) {
                    int next_x = current.first + step_x[direction];
                    int next_z = current.second + step_z[direction];
                    if (next_x < 0 || next_x >= map_width || next_z < 0 || next_z >= map_height) {
                        continue;
                    }
                    size_t next_idx = static_cast<size_t>(next_z * map_width + next_x);
                    CellType next_type = game_map.getCell(next_x, next_z).type;
                    if (next_type == CellType::wall || next_type == CellType::pit_hole || visited[next_idx]) {
                        continue;
                    }
                    visited[next_idx] = 1;
                    queue.push({next_x, next_z});
                    reachable_count++;
                }
            }

            int total_safe_count = 0;
            for (int cell_z = 0; cell_z < map_height; cell_z++) {
                for (int cell_x = 0; cell_x < map_width; cell_x++) {
                    MapCell cell = game_map.getCell(cell_x, cell_z);
                    if (cell.type == CellType::pit_hole) {
                        pit_count++;
                    } else if (cell.type != CellType::wall) {
                        total_safe_count++;
                        floor_levels.insert(cell.floor_level);
                        if (cell.visible_upper_floors > max_atrium_floors) {
                            max_atrium_floors = cell.visible_upper_floors;
                        }
                        assert(cell.visible_upper_floors <= max_story_floors);
                        assert(cell.ceiling_height >= std::max(cell.floor_height, cell.ramp_target_height) + 3.5f);
                    }
                    if (cell.type == CellType::exit_portal) {
                        exit_count++;
                    }
                }
            }

            assert(reachable_count == total_safe_count);
            assert(exit_count == 1);
            assert(max_atrium_floors >= 5);
            assert(floor_levels.size() >= 3);
            if (theme.has_pit_holes) {
                assert(pit_count > 0);
            }
        }
    }

    std::printf("[PASS] testMapGenerationStress (%d themes x 15 seeds, 160x160)\n", registry.getThemeCount());
}

// void testGameMapQueriesAndProps()
// └── verifies worldToCell floor rounding, canStandAt, line of sight, and prop blocking
static void testGameMapQueriesAndProps() {
    std::srand(42);
    ThemeRegistry registry;
    GameMap game_map;
    LightManager light_manager;
    PropManager prop_manager;
    game_map.generate(registry.getTheme(0), light_manager, prop_manager);

    assert(game_map.worldToCell(-0.1f) == -1);
    assert(game_map.worldToCell(-cell_size - 0.01f) == -2);
    assert(game_map.worldToCell(0.0f) == 0);
    assert(game_map.worldToCell(cell_size * 1.5f) == 1);

    assert(game_map.canStandAt(1.5f * cell_size, 1.5f * cell_size, player_collision_radius));
    assert(!game_map.canStandAt(0.5f * cell_size, 0.5f * cell_size, player_collision_radius));
    assert(!game_map.canStandAt(-2.0f, -2.0f, player_collision_radius));

    assert(game_map.hasLineOfSight(1.2f * cell_size, 1.2f * cell_size, 2.8f * cell_size, 2.8f * cell_size));
    assert(!game_map.hasLineOfSight(1.5f * cell_size, 1.5f * cell_size, 0.2f * cell_size, 1.5f * cell_size));

    // verify prop collision blocks overlap
    PropManager test_props;
    WorldProp pillar{PropType::office_pillar, 10.0f, 0.0f, 10.0f, 3.0f, 0.5f, 0.0f};
    test_props.addProp(pillar);
    assert(test_props.isBlockedByProp(10.2f, 10.0f, 0.25f));
    assert(!test_props.isBlockedByProp(12.0f, 10.0f, 0.25f));

    std::printf("[PASS] testGameMapQueriesAndProps\n");
}

// void testPlayerMovementAndLook()
// └── verifies wasd strafing, normalized diagonal speed, yaw wrap, pitch clamp, bob, and damage
static void testPlayerMovementAndLook() {
    std::srand(7);
    ThemeRegistry registry;
    GameMap game_map;
    LightManager light_manager;
    PropManager empty_props;
    game_map.generate(registry.getTheme(0), light_manager, empty_props);
    empty_props.clear();

    InputState input;
    Player player;
    player.reset();
    float start_x = player.getX();
    float start_z = player.getZ();
    float delta_time = 0.016f;

    input.setMoveForward(true);
    player.update(input, game_map, empty_props, delta_time);
    assert(std::fabs(player.getX() - start_x) < 0.01f);
    assert(player.getZ() > start_z);
    assert(player.getWalkBobAmount() > 0.0f);

    player.reset();
    input.clearAll();
    input.setMoveRight(true);
    player.update(input, game_map, empty_props, delta_time);
    assert(player.getX() < start_x);
    assert(std::fabs(player.getZ() - start_z) < 0.01f);

    player.reset();
    input.clearAll();
    input.setMoveLeft(true);
    player.update(input, game_map, empty_props, delta_time);
    assert(player.getX() > start_x);
    assert(std::fabs(player.getZ() - start_z) < 0.01f);

    player.reset();
    input.clearAll();
    input.setMoveForward(true);
    input.setMoveLeft(true);
    player.update(input, game_map, empty_props, delta_time);
    float diagonal_step = std::hypot(player.getX() - start_x, player.getZ() - start_z);
    assert(std::fabs(diagonal_step - player_move_speed * delta_time) < 0.001f);

    player.reset();
    player.rotateLook(-100.0f, 999.0f);
    assert(std::fabs(player.getYawAngle() - 350.0f) < 0.001f);
    assert(std::fabs(player.getPitchAngle() - max_pitch_angle) < 0.001f);
    player.rotateLook(20.0f, -999.0f);
    assert(std::fabs(player.getYawAngle() - 10.0f) < 0.001f);
    assert(std::fabs(player.getPitchAngle() + max_pitch_angle) < 0.001f);

    player.reset();
    player.rotateLook(45.0f, 0.0f);
    input.clearAll();
    input.setMoveForward(true);
    for (int step = 0; step < 60; step++) {
        player.update(input, game_map, empty_props, delta_time);
    }
    assert(player.getX() >= cell_size + player_collision_radius - 0.01f);
    assert(game_map.canStandAt(player.getX(), player.getZ(), player_collision_radius));

    player.takeDamage(2);
    assert(player.getHealth() == player_max_health - 2);
    assert(player.getDamageFlash() == 1.0f);
    for (int step = 0; step < 40; step++) {
        player.updateDamageFlash(delta_time);
    }
    assert(player.getDamageFlash() == 0.0f);

    player.takeDamage(999);
    assert(player.getHealth() == 0);
    assert(player.isDead());

    std::printf("[PASS] testPlayerMovementAndLook\n");
}

// void testWeaponDeltaTime()
// └── verifies tryFire, muzzle flash duration, and delta_time cooldown
static void testWeaponDeltaTime() {
    Weapon weapon;
    assert(weapon.tryFire());
    assert(weapon.isFiring());
    assert(weapon.isMuzzleFlashActive());
    assert(!weapon.tryFire());

    weapon.update(muzzle_flash_duration + 0.01f);
    assert(!weapon.isMuzzleFlashActive());
    assert(!weapon.tryFire());

    weapon.update(gun_cooldown_duration);
    assert(!weapon.isFiring());
    assert(weapon.tryFire());

    std::printf("[PASS] testWeaponDeltaTime\n");
}

// void testRareEntitiesAndAI()
// └── verifies rare entity count, unique open spawning, ai states, and attack cooldown
static void testRareEntitiesAndAI() {
    std::srand(123);
    ThemeRegistry registry;
    const MapTheme &theme = registry.getTheme(0);
    GameMap game_map;
    LightManager light_manager;
    PropManager prop_manager;
    game_map.generate(theme, light_manager, prop_manager);

    Player player;
    player.reset();

    EnemyManager manager;
    manager.spawnEnemies(game_map, prop_manager, player, theme.rare_enemy_count);

    assert(manager.countTotal() > 0);
    assert(manager.countTotal() <= theme.rare_enemy_count);
    assert(manager.countAlive() == manager.countTotal());

    std::set<std::pair<int, int>> seen_cells;
    std::set<int> seen_types;
    float min_distance = 6.0f * cell_size;
    for (const Enemy &enemy : manager.getEnemies()) {
        int cell_x = game_map.worldToCell(enemy.getX());
        int cell_z = game_map.worldToCell(enemy.getZ());
        assert(!game_map.isWall(cell_x, cell_z));
        // guarantee spawned entities never clip into walls or solid props
        assert(game_map.canStandAt(enemy.getX(), enemy.getZ(), enemy_collision_radius));
        assert(!prop_manager.isBlockedByProp(enemy.getX(), enemy.getZ(), enemy_collision_radius));
        assert(seen_cells.find({cell_x, cell_z}) == seen_cells.end());
        seen_cells.insert({cell_x, cell_z});
        seen_types.insert(static_cast<int>(enemy.getType()));

        float delta_x = enemy.getX() - player.getX();
        float delta_z = enemy.getZ() - player.getZ();
        float distance = std::sqrt(delta_x * delta_x + delta_z * delta_z);
        assert(distance >= min_distance - 0.001f);
    }
    if (manager.countTotal() >= 3) {
        assert(seen_types.size() >= 3);
    }

    PropManager empty_props;
    Enemy test_enemy;
    test_enemy.spawnAt(player.getX(), player.getZ() + 2.0f, 0.0f, EntityType::stalker);
    assert(test_enemy.getState() == EnemyState::idle);
    test_enemy.update(game_map, empty_props, player, 0.016f);
    assert(test_enemy.getState() == EnemyState::chase);

    test_enemy.spawnAt(player.getX(), player.getZ() + 0.3f, 0.0f, EntityType::lurker);
    int health_before = player.getHealth();
    test_enemy.update(game_map, empty_props, player, 0.016f);
    assert(test_enemy.getState() == EnemyState::attack);
    assert(player.getHealth() == health_before - 1);
    test_enemy.update(game_map, empty_props, player, 0.016f);
    assert(player.getHealth() == health_before - 1);

    for (int hit = 0; hit < enemy_max_health; hit++) {
        test_enemy.takeDamage(1);
    }
    assert(!test_enemy.isAlive());
    assert(test_enemy.getState() == EnemyState::dead);

    std::printf("[PASS] testRareEntitiesAndAI\n");
}

// void testPitFallGameOver()
// └── verifies stepping into a pit hole triggers gravity fall and kills the player
static void testPitFallGameOver() {
    std::srand(55);
    ThemeRegistry registry;
    const MapTheme &garage = registry.getTheme(1);
    GameMap game_map;
    LightManager light_manager;
    PropManager prop_manager;
    game_map.generate(garage, light_manager, prop_manager);

    // locate any generated pit hole cell
    float pit_x = -1.0f;
    float pit_z = -1.0f;
    for (int cell_z = 1; cell_z < map_height - 1 && pit_x < 0.0f; cell_z++) {
        for (int cell_x = 1; cell_x < map_width - 1 && pit_x < 0.0f; cell_x++) {
            if (game_map.getCell(cell_x, cell_z).type == CellType::pit_hole) {
                pit_x = (static_cast<float>(cell_x) + 0.5f) * cell_size;
                pit_z = (static_cast<float>(cell_z) + 0.5f) * cell_size;
            }
        }
    }
    assert(pit_x > 0.0f);
    assert(game_map.isPitAt(pit_x, pit_z));
    assert(!game_map.isSafeForEnemy(pit_x, pit_z, enemy_collision_radius));

    Player player;
    player.reset();
    player.setPosition(pit_x, pit_z, 0.0f);
    InputState idle_input;
    PropManager empty_props;

    for (int step = 0; step < 60; step++) {
        player.update(idle_input, game_map, empty_props, 0.02f);
    }
    assert(player.isFallingInPit());
    assert(player.isDead());

    std::printf("[PASS] testPitFallGameOver\n");
}

// void testPlayerJump()
// └── verifies jumping raises the player off the floor and gravity lands cleanly
static void testPlayerJump() {
    std::srand(11);
    ThemeRegistry registry;
    GameMap game_map;
    LightManager light_manager;
    PropManager empty_props;
    game_map.generate(registry.getTheme(0), light_manager, empty_props);
    empty_props.clear();

    Player player;
    player.reset();
    float ground_y = player.getY();
    assert(player.isGrounded());

    player.jump();
    assert(!player.isGrounded());

    InputState idle_input;
    player.update(idle_input, game_map, empty_props, 0.05f);
    assert(player.getY() > ground_y + 0.2f);
    assert(!player.isGrounded());
    float ceiling_y = game_map.getCeilingHeightAt(player.getX(), player.getZ(), player_collision_radius);
    assert(player.getY() <= ceiling_y - 0.30f);

    for (int step = 0; step < 60; step++) {
        player.update(idle_input, game_map, empty_props, 0.02f);
        assert(player.getY() <= ceiling_y - 0.30f);
    }
    assert(player.isGrounded());
    assert(std::fabs(player.getY() - ground_y) < 0.01f);

    std::printf("[PASS] testPlayerJump\n");
}

// int main()
// └── runs all automated logic and stress tests
int main() {
    testMapGenerationStress();
    testGameMapQueriesAndProps();
    testPlayerMovementAndLook();
    testPlayerJump();
    testWeaponDeltaTime();
    testRareEntitiesAndAI();
    testPitFallGameOver();
    std::printf("ALL TESTS PASSED\n");
    return 0;
}
