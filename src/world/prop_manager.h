#pragma once

#include <vector>

#include "core/game_config.h"
#include "world/map_theme.h"

class Player;

// stores placement and collision bounds for a single 3d prop instance
struct WorldProp {
    // visual mesh category
    PropType type;
    // base position in world coordinates
    float pos_x;
    float pos_y;
    float pos_z;
    // vertical height and horizontal collision radius
    float height;
    float radius;
    // optional rotation around the y axis in degrees
    float rotation_y;
};

// owns, collides against, and renders all procedural 3d props in the active map
class PropManager {
private:
    // list of all props placed by the map generator
    std::vector<WorldProp> props;

    // private rendering helpers
    void drawOfficePillar(const WorldProp &prop) const;
    void drawGaragePillar(const WorldProp &prop) const;

public:
    // management methods
    void clear();
    void addProp(const WorldProp &prop);

    // query and collision methods
    bool isBlockedByProp(float world_x, float world_z, float entity_radius) const;
    int getPropCount() const;
    const std::vector<WorldProp> &getProps() const;

    // rendering method
    void drawAll(GLuint wall_texture, const Player &player) const;
};
