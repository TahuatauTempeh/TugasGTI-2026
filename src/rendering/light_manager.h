#pragma once

#include <vector>

#include "core/game_config.h"
#include "world/map_theme.h"

class Player;

// stores a single localized map light source and its fixture appearance
struct MiniLight {
    // world-space light coordinates
    float pos_x;
    float pos_y;
    float pos_z;
    // linear rgb color multiplier
    float color_r;
    float color_g;
    float color_b;
    // attenuation distance in world units
    float range;
    // per-light flicker oscillation state
    float flicker_phase;
    float flicker_speed;
    bool is_flickering;
    // visual mesh style rendered at this light
    LightFixtureStyle fixture_style;
};

// manages all local mini-lights and binds the 6 closest to opengl hardware slots
class LightManager {
private:
    // all placed lights in the active map
    std::vector<MiniLight> lights;

    // private flicker helper
    float evaluateIntensity(const MiniLight &light) const;

public:
    // management methods
    void clear();
    void addLight(const MiniLight &light);
    void update(float delta_time);

    // rendering methods
    void applyNearestLights(const Player &player) const;
    void drawFixtures(const Player &player) const;

    // query method
    int getLightCount() const;
};
