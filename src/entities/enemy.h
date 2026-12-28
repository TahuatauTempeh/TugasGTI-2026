#pragma once

#include "core/game_config.h"
#include "entities/player.h"
#include "world/game_map.h"
#include "world/prop_manager.h"

// high-level ai state for one enemy entity
enum class EnemyState {
    idle,
    chase,
    attack,
    dead
};

// visual and gameplay archetype for liminal entities
enum class EntityType {
    stalker,
    lurker,
    phantom
};

// represents a single billboard entity grounded on the floor with collision and shadow
class Enemy {
private:
    // archetype controlling sprite, speed, size, and health
    EntityType entity_type;
    // world position on the x/z plane and current floor elevation
    float position_x;
    float position_z;
    float floor_y;
    // stats configured per entity type
    int health_points;
    int max_health_points;
    float move_speed;
    float sprite_height;
    float half_width;
    // current behavior state
    EnemyState state;
    // seconds left before another melee attack
    float attack_cooldown;
    // elapsed death animation timer
    float death_timer;
    // hit flash timer after getting shot
    float hit_flash_timer;
    // gentle bobbing timer for hovering phantoms
    float hover_phase;

public:
    // constructor
    Enemy();

    // lifecycle and simulation methods
    void spawnAt(float world_x, float world_z, float start_floor_y, EntityType type = EntityType::stalker);
    void update(const GameMap &game_map, const PropManager &prop_manager, Player &player, float delta_time);
    void applySeparation(const GameMap &game_map, const PropManager &prop_manager, float offset_x, float offset_z);
    void takeDamage(int amount);

    // query methods
    bool isAlive() const;
    EnemyState getState() const;
    EntityType getType() const;
    float getX() const;
    float getZ() const;
    float getFloorY() const;
    float getSpriteHeight() const;
    float distanceSquaredTo(float world_x, float world_z) const;

    // rendering methods
    void drawShadow(const Player &player) const;
    void drawBillboard(const Player &player, GLuint texture_id) const;
};
