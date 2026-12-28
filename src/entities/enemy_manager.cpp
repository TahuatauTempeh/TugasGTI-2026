#include "entities/enemy_manager.h"

#include <cstdint>

#include "rendering/texture_manager.h"

// constructor

// EnemyManager::EnemyManager()
// └── starts with an empty entity list until spawnEnemies runs
EnemyManager::EnemyManager() {
    enemies.reserve(max_enemy_count);
}

// lifecycle and combat methods

// void EnemyManager::spawnEnemies(...)
// └── spawns varied entities safely inside open tiles clear of walls and solid props
void EnemyManager::spawnEnemies(
    const GameMap &game_map,
    const PropManager &prop_manager,
    const Player &player,
    int target_count
) {
    enemies.clear();

    if (target_count <= 0) {
        return;
    }

    int clamped_target = std::min(target_count, max_enemy_count);
    std::vector<uint8_t> occupied(static_cast<size_t>(map_width * map_height), 0);

    const EntityType cycle[3] = {EntityType::stalker, EntityType::lurker, EntityType::phantom};
    float min_distance_from_spawn = 6.0f * cell_size;
    int attempt_count = 0;
    int max_attempts = 40000;

    while (static_cast<int>(enemies.size()) < clamped_target && attempt_count < max_attempts) {
        attempt_count++;
        int cell_x = 1 + std::rand() % (map_width - 2);
        int cell_z = 1 + std::rand() % (map_height - 2);
        size_t occupied_index = static_cast<size_t>(cell_z * map_width + cell_x);

        if (game_map.isWall(cell_x, cell_z) || occupied[occupied_index]) {
            continue;
        }

        float world_x = (static_cast<float>(cell_x) + 0.5f) * cell_size;
        float world_z = (static_cast<float>(cell_z) + 0.5f) * cell_size;

        // guarantee enough clearance so sprites never clip into walls, pit holes, or pillars
        if (!game_map.isSafeForEnemy(world_x, world_z, enemy_collision_radius)
            || prop_manager.isBlockedByProp(world_x, world_z, enemy_collision_radius)) {
            continue;
        }

        float delta_x = world_x - player.getX();
        float delta_z = world_z - player.getZ();
        float distance = std::sqrt(delta_x * delta_x + delta_z * delta_z);
        if (distance < min_distance_from_spawn) {
            continue;
        }

        float floor_y = game_map.getFloorHeightAt(world_x, world_z);
        EntityType chosen_type = cycle[enemies.size() % 3];

        Enemy new_enemy;
        new_enemy.spawnAt(world_x, world_z, floor_y, chosen_type);
        enemies.push_back(new_enemy);
        occupied[occupied_index] = 1;
    }
}

// void EnemyManager::updateAll(...)
// └── updates ai behavior for every entity and separates overlapping neighbors safely
void EnemyManager::updateAll(const GameMap &game_map, const PropManager &prop_manager, Player &player, float delta_time) {
    for (Enemy &enemy : enemies) {
        enemy.update(game_map, prop_manager, player, delta_time);
    }

    float min_spacing = enemy_collision_radius * 2.2f;
    float separation_speed = 3.0f * delta_time;

    for (size_t first = 0; first < enemies.size(); first++) {
        if (!enemies[first].isAlive()) {
            continue;
        }
        for (size_t second = first + 1; second < enemies.size(); second++) {
            if (!enemies[second].isAlive()) {
                continue;
            }
            float delta_x = enemies[first].getX() - enemies[second].getX();
            float delta_z = enemies[first].getZ() - enemies[second].getZ();
            float distance = std::sqrt(delta_x * delta_x + delta_z * delta_z);
            if (distance < min_spacing && distance > 0.001f) {
                float overlap = (min_spacing - distance) / min_spacing;
                float push_x = (delta_x / distance) * overlap * separation_speed;
                float push_z = (delta_z / distance) * overlap * separation_speed;
                enemies[first].applySeparation(game_map, prop_manager, push_x, push_z);
                enemies[second].applySeparation(game_map, prop_manager, -push_x, -push_z);
            }
        }
    }
}

// bool EnemyManager::processShot(const Player &player, const GameMap &game_map)
// └── runs 3d ray-cylinder hitscan using each entity's floor_y and sprite_height
bool EnemyManager::processShot(const Player &player, const GameMap &game_map) {
    float yaw_radians = degreesToRadians(player.getYawAngle());
    float pitch_radians = degreesToRadians(player.getPitchAngle());
    float cos_pitch = std::cos(pitch_radians);

    float ray_dir_x = std::cos(yaw_radians) * cos_pitch;
    float ray_dir_y = std::sin(pitch_radians);
    float ray_dir_z = std::sin(yaw_radians) * cos_pitch;

    float horizontal_length = std::sqrt(ray_dir_x * ray_dir_x + ray_dir_z * ray_dir_z);
    float flat_dir_x = horizontal_length > 0.001f ? ray_dir_x / horizontal_length : std::cos(yaw_radians);
    float flat_dir_z = horizontal_length > 0.001f ? ray_dir_z / horizontal_length : std::sin(yaw_radians);

    float enemy_hit_radius = 0.6f;
    int closest_index = -1;
    float closest_distance = enemy_sight_range + 1.0f;

    for (size_t index = 0; index < enemies.size(); index++) {
        const Enemy &enemy = enemies[index];
        if (!enemy.isAlive()) {
            continue;
        }

        float delta_x = enemy.getX() - player.getX();
        float delta_z = enemy.getZ() - player.getZ();
        float flat_distance = std::sqrt(delta_x * delta_x + delta_z * delta_z);

        if (flat_distance < 0.001f) {
            if (flat_distance < closest_distance) {
                closest_distance = flat_distance;
                closest_index = static_cast<int>(index);
            }
            continue;
        }

        if (flat_distance > enemy_sight_range || flat_distance >= closest_distance) {
            continue;
        }

        float forward_proj = delta_x * flat_dir_x + delta_z * flat_dir_z;
        if (forward_proj <= 0.0f) {
            continue;
        }

        float perp_x = delta_x - flat_dir_x * forward_proj;
        float perp_z = delta_z - flat_dir_z * forward_proj;
        float perp_distance = std::sqrt(perp_x * perp_x + perp_z * perp_z);
        if (perp_distance > enemy_hit_radius) {
            continue;
        }

        float ray_t = horizontal_length > 0.001f ? forward_proj / horizontal_length : forward_proj;
        float hit_y = player.getY() + ray_dir_y * ray_t;
        if (hit_y < enemy.getFloorY() || hit_y > enemy.getFloorY() + enemy.getSpriteHeight()) {
            continue;
        }

        if (!game_map.hasLineOfSight(player.getX(), player.getZ(), enemy.getX(), enemy.getZ())) {
            continue;
        }

        closest_distance = flat_distance;
        closest_index = static_cast<int>(index);
    }

    if (closest_index >= 0) {
        enemies[closest_index].takeDamage(1);
        return true;
    }
    return false;
}

// rendering and query methods

// void EnemyManager::drawAll(...) const
// └── sorts entities back-to-front, draws shadows when lit, then binds each entity's sprite
void EnemyManager::drawAll(const Player &player, const Lantern &lantern, const TextureManager &texture_manager) const {
    std::vector<size_t> draw_order(enemies.size());
    for (size_t index = 0; index < enemies.size(); index++) {
        draw_order[index] = index;
    }

    std::sort(draw_order.begin(), draw_order.end(), [&](size_t first_index, size_t second_index) {
        float first_distance = enemies[first_index].distanceSquaredTo(player.getX(), player.getZ());
        float second_distance = enemies[second_index].distanceSquaredTo(player.getX(), player.getZ());
        return first_distance > second_distance;
    });

    if (lantern.isEnabled()) {
        for (size_t index : draw_order) {
            enemies[index].drawShadow(player);
        }
    }

    for (size_t index : draw_order) {
        GLuint texture_id = getEntityTexture(enemies[index], texture_manager);
        enemies[index].drawBillboard(player, texture_id);
    }
}

// int EnemyManager::countAlive() const
// └── counts how many entities are still alive
int EnemyManager::countAlive() const {
    int alive_count = 0;
    for (const Enemy &enemy : enemies) {
        if (enemy.isAlive()) {
            alive_count++;
        }
    }
    return alive_count;
}

// int EnemyManager::countTotal() const
// └── returns the total number of entities spawned in the current level
int EnemyManager::countTotal() const {
    return static_cast<int>(enemies.size());
}

// const std::vector<Enemy> &EnemyManager::getEnemies() const
// └── provides read-only access to the entity list for the minimap
const std::vector<Enemy> &EnemyManager::getEnemies() const {
    return enemies;
}

// private texture lookup helper

// GLuint EnemyManager::getEntityTexture(const Enemy &enemy, const TextureManager &texture_manager) const
// └── returns the matching sprite texture id for the given entity archetype
GLuint EnemyManager::getEntityTexture(const Enemy &enemy, const TextureManager &texture_manager) const {
    if (enemy.getType() == EntityType::lurker) {
        return texture_manager.getTexture(TextureId::enemy_lurker);
    }
    if (enemy.getType() == EntityType::phantom) {
        return texture_manager.getTexture(TextureId::enemy_phantom);
    }
    return texture_manager.getTexture(TextureId::enemy_stalker);
}
