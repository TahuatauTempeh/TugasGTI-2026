#include "entities/enemy.h"

// constructor

// Enemy::Enemy()
// └── creates an inactive dead entity until spawned by EnemyManager
Enemy::Enemy()
    : entity_type(EntityType::stalker),
      position_x(-999.0f),
      position_z(-999.0f),
      floor_y(0.0f),
      health_points(0),
      max_health_points(enemy_max_health),
      move_speed(enemy_move_speed),
      sprite_height(2.45f),
      half_width(0.44f),
      state(EnemyState::dead),
      attack_cooldown(0.0f),
      death_timer(999.0f),
      hit_flash_timer(0.0f),
      hover_phase(0.0f) {
}

// lifecycle and simulation methods

// void Enemy::spawnAt(float world_x, float world_z, float start_floor_y, EntityType type)
// └── places this entity alive on the exact floor height with stats matching its archetype
void Enemy::spawnAt(float world_x, float world_z, float start_floor_y, EntityType type) {
    entity_type = type;
    position_x = world_x;
    position_z = world_z;
    floor_y = start_floor_y;

    if (type == EntityType::lurker) {
        max_health_points = 2;
        move_speed = 6.6f;
        sprite_height = 1.65f;
        half_width = 0.40f;
    } else if (type == EntityType::phantom) {
        max_health_points = 4;
        move_speed = 4.0f;
        sprite_height = 2.65f;
        half_width = 0.46f;
    } else {
        max_health_points = enemy_max_health;
        move_speed = 5.2f;
        sprite_height = 2.45f;
        half_width = 0.44f;
    }

    health_points = max_health_points;
    state = EnemyState::idle;
    attack_cooldown = 0.0f;
    death_timer = 0.0f;
    hit_flash_timer = 0.0f;
    hover_phase = static_cast<float>(std::rand() % 628) * 0.01f;
}

// void Enemy::update(...)
// └── runs sight check, chasing with wall/prop/ledge sliding, melee attack, and floor height sync
void Enemy::update(const GameMap &game_map, const PropManager &prop_manager, Player &player, float delta_time) {
    if (state == EnemyState::dead) {
        death_timer += delta_time;
        return;
    }

    hover_phase += delta_time * 2.4f;

    if (hit_flash_timer > 0.0f) {
        hit_flash_timer -= enemy_flash_decay * delta_time;
        if (hit_flash_timer < 0.0f) {
            hit_flash_timer = 0.0f;
        }
    }
    if (attack_cooldown > 0.0f) {
        attack_cooldown -= delta_time;
        if (attack_cooldown < 0.0f) {
            attack_cooldown = 0.0f;
        }
    }

    float delta_x = player.getX() - position_x;
    float delta_z = player.getZ() - position_z;
    float distance = std::sqrt(delta_x * delta_x + delta_z * delta_z);

    if (distance >= enemy_sight_range || !game_map.hasLineOfSight(position_x, position_z, player.getX(), player.getZ())) {
        state = EnemyState::idle;
        return;
    }

    if (distance < enemy_attack_range) {
        state = EnemyState::attack;
        if (attack_cooldown <= 0.0f) {
            player.takeDamage(1);
            attack_cooldown = enemy_attack_cooldown;
        }
        return;
    }

    state = EnemyState::chase;
    if (distance < 0.001f) {
        return;
    }

    float step_distance = move_speed * delta_time;
    float step_x = (delta_x / distance) * step_distance;
    float step_z = (delta_z / distance) * step_distance;

    // slide along x axis respecting walls, pit holes, steep ledges, and solid props
    float candidate_x = position_x + step_x;
    if (game_map.isSafeForEnemy(candidate_x, position_z, enemy_collision_radius)
        && game_map.canStepTo(floor_y, candidate_x, position_z, enemy_collision_radius)
        && !prop_manager.isBlockedByProp(candidate_x, position_z, enemy_collision_radius)) {
        position_x = candidate_x;
    }

    // slide along z axis respecting walls, pit holes, steep ledges, and solid props
    float candidate_z = position_z + step_z;
    if (game_map.isSafeForEnemy(position_x, candidate_z, enemy_collision_radius)
        && game_map.canStepTo(floor_y, position_x, candidate_z, enemy_collision_radius)
        && !prop_manager.isBlockedByProp(position_x, candidate_z, enemy_collision_radius)) {
        position_z = candidate_z;
    }

    // keep grounded cleanly on ramps and elevated decks
    float target_floor = game_map.getFloorHeightAt(position_x, position_z);
    floor_y += (target_floor - floor_y) * std::min(1.0f, delta_time * 12.0f);
}

// void Enemy::applySeparation(...)
// └── nudges this entity away from neighbors while blocking walls, ledges, and props
void Enemy::applySeparation(const GameMap &game_map, const PropManager &prop_manager, float offset_x, float offset_z) {
    if (state == EnemyState::dead) {
        return;
    }

    float candidate_x = position_x + offset_x;
    if (game_map.isSafeForEnemy(candidate_x, position_z, enemy_collision_radius)
        && game_map.canStepTo(floor_y, candidate_x, position_z, enemy_collision_radius)
        && !prop_manager.isBlockedByProp(candidate_x, position_z, enemy_collision_radius)) {
        position_x = candidate_x;
    }

    float candidate_z = position_z + offset_z;
    if (game_map.isSafeForEnemy(position_x, candidate_z, enemy_collision_radius)
        && game_map.canStepTo(floor_y, position_x, candidate_z, enemy_collision_radius)
        && !prop_manager.isBlockedByProp(position_x, candidate_z, enemy_collision_radius)) {
        position_z = candidate_z;
    }

    floor_y = game_map.getFloorHeightAt(position_x, position_z);
}

// void Enemy::takeDamage(int amount)
// └── subtracts health, flashes the sprite, and transitions to dead at zero
void Enemy::takeDamage(int amount) {
    if (state == EnemyState::dead || amount <= 0) {
        return;
    }

    health_points -= amount;
    hit_flash_timer = 1.0f;

    if (health_points <= 0) {
        health_points = 0;
        state = EnemyState::dead;
        death_timer = 0.0f;
    }
}

// query methods

// bool Enemy::isAlive() const
// └── returns true when this entity has not been defeated
bool Enemy::isAlive() const {
    return state != EnemyState::dead;
}

// EnemyState Enemy::getState() const
// └── returns the current ai state of this entity
EnemyState Enemy::getState() const {
    return state;
}

// EntityType Enemy::getType() const
// └── returns the archetype of this entity
EntityType Enemy::getType() const {
    return entity_type;
}

// float Enemy::getX() const
// └── returns the entity world x position
float Enemy::getX() const {
    return position_x;
}

// float Enemy::getZ() const
// └── returns the entity world z position
float Enemy::getZ() const {
    return position_z;
}

// float Enemy::getFloorY() const
// └── returns the entity current grounded floor elevation
float Enemy::getFloorY() const {
    return floor_y;
}

// float Enemy::getSpriteHeight() const
// └── returns the entity vertical billboard height
float Enemy::getSpriteHeight() const {
    return sprite_height;
}

// float Enemy::distanceSquaredTo(float world_x, float world_z) const
// └── returns squared horizontal distance to a point for fast sorting
float Enemy::distanceSquaredTo(float world_x, float world_z) const {
    float delta_x = world_x - position_x;
    float delta_z = world_z - position_z;
    return delta_x * delta_x + delta_z * delta_z;
}

// rendering methods

// void Enemy::drawShadow(const Player &player) const
// └── projects a planar shadow quad onto the entity's actual floor height
void Enemy::drawShadow(const Player &player) const {
    if (state == EnemyState::dead) {
        return;
    }

    float delta_x = player.getX() - position_x;
    float delta_z = player.getZ() - position_z;
    float distance = std::sqrt(delta_x * delta_x + delta_z * delta_z);
    if (distance < 0.01f) {
        return;
    }

    float right_x = -delta_z / distance;
    float right_z = delta_x / distance;
    float shadow_y = floor_y + 0.01f;
    float sprite_top_y = floor_y + sprite_height * 0.85f;
    float light_x = player.getX();
    float light_y = floor_y + wall_height * 1.15f;
    float light_z = player.getZ();
    float max_shadow_stretch = cell_size * 2.5f;

    float corner_x[4] = {
        position_x - right_x * half_width,
        position_x + right_x * half_width,
        position_x + right_x * half_width,
        position_x - right_x * half_width
    };
    float corner_y[4] = {floor_y + 0.02f, floor_y + 0.02f, sprite_top_y, sprite_top_y};
    float corner_z[4] = {
        position_z - right_z * half_width,
        position_z + right_z * half_width,
        position_z + right_z * half_width,
        position_z - right_z * half_width
    };

    float projected_x[4];
    float projected_z[4];
    for (int index = 0; index < 4; index++) {
        float vector_x = corner_x[index] - light_x;
        float vector_y = corner_y[index] - light_y;
        float vector_z = corner_z[index] - light_z;
        if (std::fabs(vector_y) < 0.001f) {
            projected_x[index] = corner_x[index];
            projected_z[index] = corner_z[index];
            continue;
        }
        float ratio = (shadow_y - light_y) / vector_y;
        float target_x = light_x + ratio * vector_x;
        float target_z = light_z + ratio * vector_z;

        float offset_x = target_x - position_x;
        float offset_z = target_z - position_z;
        float stretch = std::sqrt(offset_x * offset_x + offset_z * offset_z);
        if (stretch > max_shadow_stretch) {
            float clamp_scale = max_shadow_stretch / stretch;
            target_x = position_x + offset_x * clamp_scale;
            target_z = position_z + offset_z * clamp_scale;
        }

        projected_x[index] = target_x;
        projected_z[index] = target_z;
    }

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float shadow_alpha = entity_type == EntityType::phantom ? 0.16f : 0.34f;
    glColor4f(0.0f, 0.0f, 0.0f, shadow_alpha);
    glBegin(GL_QUADS);
    for (int index = 0; index < 4; index++) {
        glVertex3f(projected_x[index], shadow_y, projected_z[index]);
    }
    glEnd();

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

// void Enemy::drawBillboard(const Player &player, GLuint texture_id) const
// └── draws the grounded camera-facing entity sprite, death collapse, and hp bar
void Enemy::drawBillboard(const Player &player, GLuint texture_id) const {
    if (state == EnemyState::dead && death_timer > enemy_death_duration) {
        return;
    }

    float delta_x = player.getX() - position_x;
    float delta_z = player.getZ() - position_z;
    float distance = std::sqrt(delta_x * delta_x + delta_z * delta_z);
    if (distance < 0.01f) {
        return;
    }

    float right_x = -delta_z / distance;
    float right_z = delta_x / distance;
    float hover_offset = (entity_type == EntityType::phantom && state != EnemyState::dead)
        ? (0.14f + 0.10f * std::sin(hover_phase))
        : 0.0f;

    float bottom_y = floor_y + 0.02f + hover_offset;
    float top_y = bottom_y + sprite_height;
    float current_half_width = half_width;

    if (state == EnemyState::dead) {
        float collapse = std::fmin(death_timer, 1.0f);
        bottom_y = floor_y + 0.02f;
        top_y = floor_y + 0.25f + (sprite_height - 0.25f) * (1.0f - collapse);
        current_half_width = half_width + death_timer * 0.25f;
    }

    float left_x = position_x - right_x * current_half_width;
    float left_z = position_z - right_z * current_half_width;
    float right_corner_x = position_x + right_x * current_half_width;
    float right_corner_z = position_z + right_z * current_half_width;

    float alpha = 1.0f;
    if (entity_type == EntityType::phantom && state != EnemyState::dead) {
        alpha = 0.72f + 0.16f * std::sin(hover_phase * 1.3f);
    }
    if (state == EnemyState::dead && death_timer > 1.0f) {
        alpha = std::max(0.0f, 1.0f - (death_timer - 1.0f) / 0.5f);
    }

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (state == EnemyState::dead) {
        glColor4f(0.8f, 0.3f, 0.3f, alpha);
    } else if (state == EnemyState::attack) {
        glColor4f(1.0f, 0.35f + hit_flash_timer * 0.35f, 0.35f, alpha);
    } else if (state == EnemyState::chase) {
        glColor4f(1.0f, 0.7f + hit_flash_timer * 0.25f, 0.55f, alpha);
    } else {
        glColor4f(1.0f, 1.0f - hit_flash_timer * 0.35f, 1.0f - hit_flash_timer * 0.35f, alpha);
    }

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texture_id);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f);
    glVertex3f(left_x, bottom_y, left_z);
    glTexCoord2f(1.0f, 0.0f);
    glVertex3f(right_corner_x, bottom_y, right_corner_z);
    glTexCoord2f(1.0f, 1.0f);
    glVertex3f(right_corner_x, top_y, right_corner_z);
    glTexCoord2f(0.0f, 1.0f);
    glVertex3f(left_x, top_y, left_z);
    glEnd();
    glDisable(GL_TEXTURE_2D);

    // subtle floating health bar when damaged or chasing
    if (state != EnemyState::dead && (health_points < max_health_points || state == EnemyState::chase || state == EnemyState::attack)) {
        float bar_y = top_y + 0.14f;
        float bar_half_width = current_half_width * 0.85f;
        float health_ratio = static_cast<float>(health_points) / static_cast<float>(max_health_points);

        glColor4f(0.35f, 0.05f, 0.05f, 0.85f);
        glBegin(GL_QUADS);
        glVertex3f(position_x - right_x * bar_half_width, bar_y, position_z - right_z * bar_half_width);
        glVertex3f(position_x + right_x * bar_half_width, bar_y, position_z + right_z * bar_half_width);
        glVertex3f(position_x + right_x * bar_half_width, bar_y + 0.08f, position_z + right_z * bar_half_width);
        glVertex3f(position_x - right_x * bar_half_width, bar_y + 0.08f, position_z - right_z * bar_half_width);
        glEnd();

        float filled_offset = bar_half_width * 2.0f * health_ratio - bar_half_width;
        glColor4f(1.0f - health_ratio, health_ratio, 0.0f, 0.9f);
        glBegin(GL_QUADS);
        glVertex3f(position_x - right_x * bar_half_width, bar_y, position_z - right_z * bar_half_width);
        glVertex3f(position_x + right_x * filled_offset, bar_y, position_z + right_z * filled_offset);
        glVertex3f(position_x + right_x * filled_offset, bar_y + 0.08f, position_z + right_z * filled_offset);
        glVertex3f(position_x - right_x * bar_half_width, bar_y + 0.08f, position_z - right_z * bar_half_width);
        glEnd();
    }

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}
