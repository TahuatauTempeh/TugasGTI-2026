#pragma once

#include <vector>

#include "core/game_config.h"
#include "entities/enemy.h"
#include "entities/lantern.h"
#include "entities/player.h"
#include "world/game_map.h"
#include "world/prop_manager.h"

class TextureManager;

// owns and coordinates all liminal entity instances in the current level
class EnemyManager {
private:
    // container holding all spawned entities for the active map
    std::vector<Enemy> enemies;

    // private texture lookup helper
    GLuint getEntityTexture(const Enemy &enemy, const TextureManager &texture_manager) const;

public:
    // constructor
    EnemyManager();

    // lifecycle and combat methods
    void spawnEnemies(const GameMap &game_map, const PropManager &prop_manager, const Player &player, int target_count);
    void updateAll(const GameMap &game_map, const PropManager &prop_manager, Player &player, float delta_time);
    bool processShot(const Player &player, const GameMap &game_map);

    // rendering and query methods
    void drawAll(const Player &player, const Lantern &lantern, const TextureManager &texture_manager) const;
    int countAlive() const;
    int countTotal() const;
    const std::vector<Enemy> &getEnemies() const;
};
