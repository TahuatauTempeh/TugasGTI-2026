#include "rendering/light_manager.h"

#include "entities/player.h"

// management methods

// void LightManager::clear()
// └── removes all lights when generating a new map
void LightManager::clear() {
    lights.clear();
}

// void LightManager::addLight(const MiniLight &light)
// └── registers one mini-light source into the active map
void LightManager::addLight(const MiniLight &light) {
    lights.push_back(light);
}

// void LightManager::update(float delta_time)
// └── advances flicker phase timers for every light
void LightManager::update(float delta_time) {
    for (MiniLight &light : lights) {
        if (light.is_flickering) {
            light.flicker_phase += delta_time * light.flicker_speed;
        }
    }
}

// rendering methods

// void LightManager::applyNearestLights(const Player &player) const
// └── binds the 6 closest mini-lights to GL_LIGHT2..GL_LIGHT7 for opengl 2.1
void LightManager::applyNearestLights(const Player &player) const {
    const int max_slots = 6;

    // build sorted indices ordered by distance squared from the player
    std::vector<size_t> indices(lights.size());
    for (size_t index = 0; index < lights.size(); index++) {
        indices[index] = index;
    }

    size_t sort_count = std::min(indices.size(), static_cast<size_t>(max_slots));
    std::partial_sort(indices.begin(), indices.begin() + static_cast<ptrdiff_t>(sort_count), indices.end(), [&](size_t first_idx, size_t second_idx) {
        float first_dx = lights[first_idx].pos_x - player.getX();
        float first_dy = lights[first_idx].pos_y - player.getY();
        float first_dz = lights[first_idx].pos_z - player.getZ();
        float second_dx = lights[second_idx].pos_x - player.getX();
        float second_dy = lights[second_idx].pos_y - player.getY();
        float second_dz = lights[second_idx].pos_z - player.getZ();
        float first_dist = first_dx * first_dx + first_dy * first_dy + first_dz * first_dz;
        float second_dist = second_dx * second_dx + second_dy * second_dy + second_dz * second_dz;
        return first_dist < second_dist;
    });

    for (int slot = 0; slot < max_slots; slot++) {
        GLenum light_enum = static_cast<GLenum>(GL_LIGHT2 + slot);
        if (slot >= static_cast<int>(indices.size())) {
            glDisable(light_enum);
            continue;
        }

        const MiniLight &light = lights[indices[static_cast<size_t>(slot)]];
        float intensity = evaluateIntensity(light);
        float safe_range = light.range > 0.5f ? light.range : 1.0f;

        GLfloat position[4] = {light.pos_x, light.pos_y - 0.12f, light.pos_z, 1.0f};
        GLfloat diffuse[4] = {
            light.color_r * intensity * 0.95f,
            light.color_g * intensity * 0.95f,
            light.color_b * intensity * 0.95f,
            1.0f
        };
        GLfloat specular[4] = {
            light.color_r * intensity * 0.15f,
            light.color_g * intensity * 0.15f,
            light.color_b * intensity * 0.15f,
            1.0f
        };
        GLfloat ambient[4] = {0.0f, 0.0f, 0.0f, 1.0f};

        glEnable(light_enum);
        glLightfv(light_enum, GL_POSITION, position);
        glLightfv(light_enum, GL_DIFFUSE, diffuse);
        glLightfv(light_enum, GL_SPECULAR, specular);
        glLightfv(light_enum, GL_AMBIENT, ambient);

        glLightf(light_enum, GL_CONSTANT_ATTENUATION, 0.55f);
        glLightf(light_enum, GL_LINEAR_ATTENUATION, 1.2f / safe_range);
        glLightf(light_enum, GL_QUADRATIC_ATTENUATION, 2.2f / (safe_range * safe_range));
    }
}

// void LightManager::drawFixtures(const Player &player) const
// └── renders distance-culled emissive ceiling panels or bulb meshes near the player
void LightManager::drawFixtures(const Player &player) const {
    float max_dist = static_cast<float>(render_view_radius_cells) * cell_size;
    float max_dist_sq = max_dist * max_dist;

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);

    for (const MiniLight &light : lights) {
        float delta_x = light.pos_x - player.getX();
        float delta_z = light.pos_z - player.getZ();
        if (delta_x * delta_x + delta_z * delta_z > max_dist_sq) {
            continue;
        }
        float intensity = evaluateIntensity(light);
        float panel_y = light.pos_y - 0.02f;

        if (light.fixture_style == LightFixtureStyle::ceiling_panel) {
            // dark metallic trim bezel around the fluorescent diffuser
            float bezel_half = 0.56f;
            float inner_half = 0.48f;
            glColor3f(0.18f, 0.18f, 0.15f);
            glBegin(GL_QUADS);
            glVertex3f(light.pos_x - bezel_half, panel_y, light.pos_z - bezel_half);
            glVertex3f(light.pos_x + bezel_half, panel_y, light.pos_z - bezel_half);
            glVertex3f(light.pos_x + bezel_half, panel_y, light.pos_z + bezel_half);
            glVertex3f(light.pos_x - bezel_half, panel_y, light.pos_z + bezel_half);
            glEnd();

            // glowing fluorescent panel face slightly below the bezel
            float glow_y = panel_y - 0.01f;
            glColor3f(
                std::min(1.0f, light.color_r * (0.28f + 0.72f * intensity)),
                std::min(1.0f, light.color_g * (0.28f + 0.72f * intensity)),
                std::min(1.0f, light.color_b * (0.28f + 0.72f * intensity))
            );
            glBegin(GL_QUADS);
            glVertex3f(light.pos_x - inner_half, glow_y, light.pos_z - inner_half);
            glVertex3f(light.pos_x + inner_half, glow_y, light.pos_z - inner_half);
            glVertex3f(light.pos_x + inner_half, glow_y, light.pos_z + inner_half);
            glVertex3f(light.pos_x - inner_half, glow_y, light.pos_z + inner_half);
            glEnd();
        } else if (light.fixture_style == LightFixtureStyle::sodium_strip) {
            // hanging rectangular sodium-vapor tube fixture suspended slightly below ceiling
            float hang_y = panel_y - 0.14f;
            float half_w = 0.85f;
            float half_d = 0.14f;

            // metal housing bar above the glowing tube
            glColor3f(0.16f, 0.17f, 0.18f);
            glBegin(GL_QUADS);
            glVertex3f(light.pos_x - half_w - 0.06f, hang_y + 0.02f, light.pos_z - half_d - 0.04f);
            glVertex3f(light.pos_x + half_w + 0.06f, hang_y + 0.02f, light.pos_z - half_d - 0.04f);
            glVertex3f(light.pos_x + half_w + 0.06f, hang_y + 0.02f, light.pos_z + half_d + 0.04f);
            glVertex3f(light.pos_x - half_w - 0.06f, hang_y + 0.02f, light.pos_z + half_d + 0.04f);
            glEnd();

            // vertical suspension rods
            glColor3f(0.22f, 0.22f, 0.24f);
            glBegin(GL_LINES);
            glVertex3f(light.pos_x - half_w * 0.7f, light.pos_y, light.pos_z);
            glVertex3f(light.pos_x - half_w * 0.7f, hang_y + 0.02f, light.pos_z);
            glVertex3f(light.pos_x + half_w * 0.7f, light.pos_y, light.pos_z);
            glVertex3f(light.pos_x + half_w * 0.7f, hang_y + 0.02f, light.pos_z);
            glEnd();

            // warm amber glowing diffuser bar
            glColor3f(
                std::min(1.0f, light.color_r * (0.30f + 0.70f * intensity)),
                std::min(1.0f, light.color_g * (0.30f + 0.70f * intensity)),
                std::min(1.0f, light.color_b * (0.30f + 0.70f * intensity))
            );
            glBegin(GL_QUADS);
            glVertex3f(light.pos_x - half_w, hang_y, light.pos_z - half_d);
            glVertex3f(light.pos_x + half_w, hang_y, light.pos_z - half_d);
            glVertex3f(light.pos_x + half_w, hang_y, light.pos_z + half_d);
            glVertex3f(light.pos_x - half_w, hang_y, light.pos_z + half_d);
            glEnd();
        } else {
            // fallback small glowing bulb quad for non-panel themes
            float bulb_half = 0.16f;
            glColor3f(
                std::min(1.0f, light.color_r * intensity),
                std::min(1.0f, light.color_g * intensity),
                std::min(1.0f, light.color_b * intensity)
            );
            glBegin(GL_QUADS);
            glVertex3f(light.pos_x - bulb_half, panel_y, light.pos_z - bulb_half);
            glVertex3f(light.pos_x + bulb_half, panel_y, light.pos_z - bulb_half);
            glVertex3f(light.pos_x + bulb_half, panel_y, light.pos_z + bulb_half);
            glVertex3f(light.pos_x - bulb_half, panel_y, light.pos_z + bulb_half);
            glEnd();
        }
    }

    glEnable(GL_LIGHTING);
}

// query method

// int LightManager::getLightCount() const
// └── returns the total number of mini-lights placed in the current map
int LightManager::getLightCount() const {
    return static_cast<int>(lights.size());
}

// private flicker helper

// float LightManager::evaluateIntensity(const MiniLight &light) const
// └── computes a subtle buzzing brightness factor for flickering fluorescent fixtures
float LightManager::evaluateIntensity(const MiniLight &light) const {
    if (!light.is_flickering) {
        return 1.0f;
    }

    float wave = std::sin(light.flicker_phase) * std::sin(light.flicker_phase * 2.7f);
    // brief stutter dips simulate a dying fluorescent ballast
    if (wave > 0.72f) {
        return 0.25f;
    }
    return 0.85f + 0.15f * wave;
}
