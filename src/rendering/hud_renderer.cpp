#include "rendering/hud_renderer.h"

#include "rendering/bitmap_font.h"

// constructor

// HudRenderer::HudRenderer()
// └── starts with the minimap hidden until toggled with M
HudRenderer::HudRenderer() : show_minimap(false) {
}

// state and rendering methods

// void HudRenderer::toggleMinimap()
// └── shows or hides the top-right corner minimap
void HudRenderer::toggleMinimap() {
    show_minimap = !show_minimap;
}

// bool HudRenderer::isMinimapVisible() const
// └── returns true if the minimap is currently enabled
bool HudRenderer::isMinimapVisible() const {
    return show_minimap;
}

// void HudRenderer::draw(...) const
// └── draws damage flash, hp bar, enemy counter, controls, crosshair, minimap, and end screens
void HudRenderer::draw(
    int viewport_width,
    int viewport_height,
    float ui_scale,
    const GameMap &game_map,
    const Player &player,
    const Weapon &weapon,
    const EnemyManager &enemy_manager,
    bool is_lantern_on,
    float hit_marker_timer,
    float display_fps,
    bool is_victory
) const {
    (void)is_lantern_on;
    (void)display_fps;
    float scale = ui_scale > 0.5f ? ui_scale : 1.0f;

    // set up 2d orthographic screen coordinates
    glViewport(0, 0, viewport_width, viewport_height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, static_cast<double>(viewport_width), 0.0, static_cast<double>(viewport_height), -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // full-screen red flash when the player takes damage
    float damage_flash = player.getDamageFlash();
    if (damage_flash > 0.0f) {
        glColor4f(0.9f, 0.05f, 0.05f, damage_flash * 0.45f);
        glBegin(GL_QUADS);
        glVertex2f(0.0f, 0.0f);
        glVertex2f(static_cast<float>(viewport_width), 0.0f);
        glVertex2f(static_cast<float>(viewport_width), static_cast<float>(viewport_height));
        glVertex2f(0.0f, static_cast<float>(viewport_height));
        glEnd();
    }

    // dark strip along the bottom edge so control hint stays legible
    glColor4f(0.05f, 0.05f, 0.04f, 0.55f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, 0.0f);
    glVertex2f(static_cast<float>(viewport_width), 0.0f);
    glVertex2f(static_cast<float>(viewport_width), 26.0f * scale);
    glVertex2f(0.0f, 26.0f * scale);
    glEnd();

    // compact control hint along the bottom edge
    glColor4f(0.95f, 0.94f, 0.80f, 1.0f);
    const char *control_hint = "[WASD] Move [SPACE] Jump [Mouse] Aim [LMB] Shoot [F] Lantern [M] Map [ / ] Level [TAB] Cursor [R] Reset [ESC] Quit";
    BitmapFont::drawText(12.0f * scale, 9.0f * scale, 1.25f * scale, control_hint);

    // center crosshair that flashes orange during muzzle flash
    float center_x = static_cast<float>(viewport_width) * 0.5f;
    float center_y = static_cast<float>(viewport_height) * 0.5f;
    float arm = 9.0f * scale;
    bool flash_crosshair = weapon.isMuzzleFlashActive();
    glColor3f(1.0f, flash_crosshair ? 0.3f : 1.0f, flash_crosshair ? 0.1f : 0.6f);
    glLineWidth(2.0f * scale);
    glBegin(GL_LINES);
    glVertex2f(center_x - arm, center_y);
    glVertex2f(center_x + arm, center_y);
    glVertex2f(center_x, center_y - arm);
    glVertex2f(center_x, center_y + arm);
    glEnd();

    // diagonal red hit-marker X when a shot damages an enemy
    if (hit_marker_timer > 0.0f) {
        float inner = 5.0f * scale;
        float outer = 14.0f * scale;
        float alpha = std::min(1.0f, hit_marker_timer * 5.0f);
        glColor4f(1.0f, 0.25f, 0.15f, alpha);
        glLineWidth(2.5f * scale);
        glBegin(GL_LINES);
        glVertex2f(center_x - outer, center_y - outer);
        glVertex2f(center_x - inner, center_y - inner);
        glVertex2f(center_x + outer, center_y - outer);
        glVertex2f(center_x + inner, center_y - inner);
        glVertex2f(center_x - outer, center_y + outer);
        glVertex2f(center_x - inner, center_y + inner);
        glVertex2f(center_x + outer, center_y + outer);
        glVertex2f(center_x + inner, center_y + inner);
        glEnd();
    }

    // draw optional corner minimap before end overlays so they cover it cleanly
    if (show_minimap) {
        drawMinimap(viewport_width, viewport_height, scale, game_map, player, enemy_manager);
        // restore full-window viewport and orthographic projection after minimap
        glViewport(0, 0, viewport_width, viewport_height);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0.0, static_cast<double>(viewport_width), 0.0, static_cast<double>(viewport_height), -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
    }

    // game over overlay
    if (player.isDead()) {
        glColor4f(0.0f, 0.0f, 0.0f, 0.72f);
        glBegin(GL_QUADS);
        glVertex2f(0.0f, 0.0f);
        glVertex2f(static_cast<float>(viewport_width), 0.0f);
        glVertex2f(static_cast<float>(viewport_width), static_cast<float>(viewport_height));
        glVertex2f(0.0f, static_cast<float>(viewport_height));
        glEnd();

        glColor4f(1.0f, 0.15f, 0.15f, 1.0f);
        const char *game_over_text = "== KAMU MATI ==  Tekan R untuk restart";
        float text_width = BitmapFont::measureWidth(2.5f * scale, game_over_text);
        BitmapFont::drawText(center_x - text_width * 0.5f, center_y, 2.5f * scale, game_over_text);
    } else if (is_victory) {
        // victory overlay when all enemies are defeated
        glColor4f(0.0f, 0.0f, 0.0f, 0.62f);
        glBegin(GL_QUADS);
        glVertex2f(0.0f, 0.0f);
        glVertex2f(static_cast<float>(viewport_width), 0.0f);
        glVertex2f(static_cast<float>(viewport_width), static_cast<float>(viewport_height));
        glVertex2f(0.0f, static_cast<float>(viewport_height));
        glEnd();

        glColor4f(0.3f, 1.0f, 0.4f, 1.0f);
        const char *victory_text = "== SEMUA MUSUH DIKALAHKAN! ==  Tekan R untuk main lagi";
        float text_width = BitmapFont::measureWidth(2.5f * scale, victory_text);
        BitmapFont::drawText(center_x - text_width * 0.5f, center_y, 2.5f * scale, victory_text);
    }

    // restore default opengl state after hud drawing
    glDisable(GL_BLEND);
    glLineWidth(1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

// private helpers

// void HudRenderer::drawMinimap(...) const
// └── draws a player-centered local radar showing walls, multi-floor elevation, atriums, and enemies
void HudRenderer::drawMinimap(int viewport_width, int viewport_height, float ui_scale, const GameMap &game_map, const Player &player, const EnemyManager &enemy_manager) const {
    int minimap_size = static_cast<int>(160.0f * ui_scale);
    int margin = static_cast<int>(10.0f * ui_scale);
    int origin_x = viewport_width - minimap_size - margin;
    int origin_y = viewport_height - minimap_size - margin;

    const int radar_radius_cells = 24;
    float radar_half_world = static_cast<float>(radar_radius_cells) * cell_size;

    glViewport(origin_x, origin_y, minimap_size, minimap_size);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(
        static_cast<double>(player.getX() - radar_half_world),
        static_cast<double>(player.getX() + radar_half_world),
        static_cast<double>(player.getZ() + radar_half_world),
        static_cast<double>(player.getZ() - radar_half_world),
        -1.0,
        1.0
    );

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // semi-transparent dark backdrop
    glColor4f(0.1f, 0.1f, 0.08f, 0.85f);
    glBegin(GL_QUADS);
    glVertex2f(player.getX() - radar_half_world, player.getZ() - radar_half_world);
    glVertex2f(player.getX() + radar_half_world, player.getZ() - radar_half_world);
    glVertex2f(player.getX() + radar_half_world, player.getZ() + radar_half_world);
    glVertex2f(player.getX() - radar_half_world, player.getZ() + radar_half_world);
    glEnd();

    int center_cell_x = game_map.worldToCell(player.getX());
    int center_cell_z = game_map.worldToCell(player.getZ());
    int min_x = std::max(0, center_cell_x - radar_radius_cells - 1);
    int max_x = std::min(map_width - 1, center_cell_x + radar_radius_cells + 1);
    int min_z = std::max(0, center_cell_z - radar_radius_cells - 1);
    int max_z = std::min(map_height - 1, center_cell_z + radar_radius_cells + 1);

    // draw local cells shaded by floor_level and highlighting open multi-story atriums
    int theme_id = game_map.getActiveTheme().theme_id;
    bool is_garage = (theme_id == 1);
    bool is_pool = (theme_id == 2);
    glBegin(GL_QUADS);
    for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            float pos_x = static_cast<float>(cell_x) * cell_size;
            float pos_z = static_cast<float>(cell_z) * cell_size;
            MapCell cell = game_map.getCell(cell_x, cell_z);
            float level_boost = static_cast<float>(std::max(0, cell.floor_level - 1)) * 0.045f;

            if (cell.type == CellType::pit_hole) {
                glColor3f(0.02f, 0.02f, 0.03f);
            } else if (cell.type == CellType::water) {
                glColor3f(0.28f, 0.72f, 0.84f);
            } else if (cell.type == CellType::exit_portal) {
                glColor3f(0.2f, 0.95f, 0.85f);
            } else if (cell.type == CellType::wall) {
                if (is_pool) {
                    glColor3f(0.76f, 0.84f, 0.86f);
                } else if (is_garage) {
                    glColor3f(0.38f, 0.41f, 0.45f);
                } else {
                    glColor3f(0.45f, 0.42f, 0.30f);
                }
            } else if (cell.type == CellType::ramp_north || cell.type == CellType::ramp_south
                || cell.type == CellType::ramp_east || cell.type == CellType::ramp_west) {
                glColor3f(0.86f, 0.68f, 0.22f);
            } else if (cell.visible_upper_floors >= 2) {
                // subtle cool highlight for open multi-story atriums and atrium hallways
                glColor3f(
                    std::min(1.0f, 0.44f + level_boost),
                    std::min(1.0f, 0.50f + level_boost),
                    std::min(1.0f, 0.62f + level_boost)
                );
            } else if (cell.floor_level >= 2 || cell.floor_height > 0.2f) {
                if (is_pool) {
                    glColor3f(std::min(1.0f, 0.56f + level_boost), std::min(1.0f, 0.68f + level_boost), std::min(1.0f, 0.72f + level_boost));
                } else if (is_garage) {
                    glColor3f(std::min(1.0f, 0.26f + level_boost), std::min(1.0f, 0.29f + level_boost), std::min(1.0f, 0.33f + level_boost));
                } else {
                    glColor3f(std::min(1.0f, 0.32f + level_boost), std::min(1.0f, 0.30f + level_boost), std::min(1.0f, 0.22f + level_boost));
                }
            } else {
                if (is_pool) {
                    glColor3f(0.40f, 0.52f, 0.56f);
                } else if (is_garage) {
                    glColor3f(0.16f, 0.18f, 0.21f);
                } else {
                    glColor3f(0.20f, 0.19f, 0.15f);
                }
            }
            glVertex2f(pos_x, pos_z);
            glVertex2f(pos_x + cell_size, pos_z);
            glVertex2f(pos_x + cell_size, pos_z + cell_size);
            glVertex2f(pos_x, pos_z + cell_size);
        }
    }
    glEnd();

    // draw living enemies inside the radar window as colored dots
    float marker_size = 1.15f;
    for (const Enemy &enemy : enemy_manager.getEnemies()) {
        if (!enemy.isAlive()) {
            continue;
        }
        bool is_alert = enemy.getState() == EnemyState::chase || enemy.getState() == EnemyState::attack;
        glColor3f(is_alert ? 1.0f : 0.3f, is_alert ? 0.2f : 0.9f, 0.2f);
        glBegin(GL_QUADS);
        glVertex2f(enemy.getX() - marker_size, enemy.getZ() - marker_size);
        glVertex2f(enemy.getX() + marker_size, enemy.getZ() - marker_size);
        glVertex2f(enemy.getX() + marker_size, enemy.getZ() + marker_size);
        glVertex2f(enemy.getX() - marker_size, enemy.getZ() + marker_size);
        glEnd();
    }

    // draw directional yellow arrow for the player
    float angle_radians = degreesToRadians(player.getYawAngle());
    float tip_x = player.getX() + std::cos(angle_radians) * 3.0f;
    float tip_z = player.getZ() + std::sin(angle_radians) * 3.0f;
    float left_x = player.getX() + std::cos(angle_radians + 2.4f) * 1.9f;
    float left_z = player.getZ() + std::sin(angle_radians + 2.4f) * 1.9f;
    float right_x = player.getX() + std::cos(angle_radians - 2.4f) * 1.9f;
    float right_z = player.getZ() + std::sin(angle_radians - 2.4f) * 1.9f;

    glColor3f(1.0f, 0.85f, 0.1f);
    glBegin(GL_TRIANGLES);
    glVertex2f(tip_x, tip_z);
    glVertex2f(left_x, left_z);
    glVertex2f(right_x, right_z);
    glEnd();
}
