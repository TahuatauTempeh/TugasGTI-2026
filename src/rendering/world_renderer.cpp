#include "rendering/world_renderer.h"

// camera and world rendering methods

// void WorldRenderer::applyCamera(const Player &player, int window_width, int window_height) const
// └── sets up perspective projection (extended far clip for 10-story atriums) and camera look
void WorldRenderer::applyCamera(const Player &player, int window_width, int window_height) const {
    float yaw_radians = degreesToRadians(player.getYawAngle());
    float pitch_radians = degreesToRadians(player.getPitchAngle());
    float cos_pitch = std::cos(pitch_radians);

    float eye_y = player.getY() + std::sin(player.getWalkBobPhase() * 2.0f) * 0.035f * player.getWalkBobAmount();

    float look_x = player.getX() + std::cos(yaw_radians) * cos_pitch;
    float look_y = eye_y + std::sin(pitch_radians);
    float look_z = player.getZ() + std::sin(yaw_radians) * cos_pitch;

    glViewport(0, 0, window_width, window_height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(70.0, static_cast<double>(window_width) / static_cast<double>(window_height), 0.1, 240.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(player.getX(), eye_y, player.getZ(), look_x, look_y, look_z, 0.0, 1.0, 0.0);
}

// void WorldRenderer::drawFloorAndCeiling(...) const
// └── draws distance-culled floors, ramps, ceilings, stacked atrium balconies, water, and exit
void WorldRenderer::drawFloorAndCeiling(const GameMap &game_map, const Player &player, const TextureManager &texture_manager) const {
    int min_x = 0;
    int max_x = map_width - 1;
    int min_z = 0;
    int max_z = map_height - 1;
    computeViewBounds(player, min_x, max_x, min_z, max_z);

    glEnable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);

    // pass 1: walkable floors, sloped ramps, and step risers
    glBindTexture(GL_TEXTURE_2D, texture_manager.getTexture(TextureId::floor));
    for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            if (!game_map.isWall(cell_x, cell_z)) {
                drawFloorAndRiser(game_map, cell_x, cell_z);
            }
        }
    }

    // pass 2: variable-height ceilings using ceiling texture
    glBindTexture(GL_TEXTURE_2D, texture_manager.getTexture(TextureId::ceiling));
    for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            if (!game_map.isWall(cell_x, cell_z)) {
                drawCeiling(game_map, cell_x, cell_z);
            }
        }
    }

    // pass 2b: vertical ceiling drop walls rendered with wall texture so they never look sideways
    glBindTexture(GL_TEXTURE_2D, texture_manager.getTexture(TextureId::wall));
    for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            if (!game_map.isWall(cell_x, cell_z)) {
                drawCeilingDrops(game_map, cell_x, cell_z);
            }
        }
    }

    glDisable(GL_TEXTURE_2D);

    // pass 3: translucent water surfaces drawn after all opaque geometry with depth writes off
    drawWaterSurfaces(game_map, min_x, max_x, min_z, max_z);

    // pass 4: glowing exit portal marker
    for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            if (game_map.getCell(cell_x, cell_z).type == CellType::exit_portal) {
                drawExitPortal(game_map, cell_x, cell_z);
            }
        }
    }
}

// void WorldRenderer::drawMaze(const GameMap &game_map, const Player &player, const TextureManager &texture_manager) const
// └── draws distance-culled exposed vertical wall faces matching tall neighboring ceilings
void WorldRenderer::drawMaze(const GameMap &game_map, const Player &player, const TextureManager &texture_manager) const {
    int min_x = 0;
    int max_x = map_width - 1;
    int min_z = 0;
    int max_z = map_height - 1;
    computeViewBounds(player, min_x, max_x, min_z, max_z);

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texture_manager.getTexture(TextureId::wall));
    glColor3f(1.0f, 1.0f, 1.0f);

    for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            if (game_map.isWall(cell_x, cell_z)) {
                drawWallFaces(game_map, cell_x, cell_z);
            }
        }
    }

    glDisable(GL_TEXTURE_2D);
}

// private helpers

// void WorldRenderer::computeViewBounds(...) const
// └── clamps the active render window around the player for smooth 10x map performance
void WorldRenderer::computeViewBounds(const Player &player, int &min_x, int &max_x, int &min_z, int &max_z) const {
    int player_cell_x = static_cast<int>(std::floor(player.getX() / cell_size));
    int player_cell_z = static_cast<int>(std::floor(player.getZ() / cell_size));

    min_x = std::max(0, player_cell_x - render_view_radius_cells);
    max_x = std::min(map_width - 1, player_cell_x + render_view_radius_cells);
    min_z = std::max(0, player_cell_z - render_view_radius_cells);
    max_z = std::min(map_height - 1, player_cell_z + render_view_radius_cells);
}

// void WorldRenderer::drawFloorAndRiser(const GameMap &game_map, int cell_x, int cell_z) const
// └── draws floors, sloped ramps, pit shafts, and step risers
void WorldRenderer::drawFloorAndRiser(const GameMap &game_map, int cell_x, int cell_z) const {
    MapCell cell = game_map.getCell(cell_x, cell_z);
    float min_x = static_cast<float>(cell_x) * cell_size;
    float max_x = min_x + cell_size;
    float min_z = static_cast<float>(cell_z) * cell_size;
    float max_z = min_z + cell_size;

    // draw a deep dark shaft for deadly floor pit holes instead of a walkable floor
    if (cell.type == CellType::pit_hole) {
        float pit_bottom = -10.0f;
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.03f, 0.03f, 0.04f);

        auto drawPitWall = [&](int nx, int nz, float ax, float az, float bx, float bz, float in_x, float in_z) {
            MapCell neighbor = game_map.getCell(nx, nz);
            if (neighbor.type == CellType::pit_hole) {
                return;
            }
            float rim_y = (neighbor.type == CellType::wall) ? 0.0f : neighbor.floor_height;
            glBegin(GL_QUADS);
            glVertex3f(ax, pit_bottom, az);
            glVertex3f(bx, pit_bottom, bz);
            glVertex3f(bx, rim_y, bz);
            glVertex3f(ax, rim_y, az);
            glEnd();

            // nudge warning rim slightly inward so it never z-fights against the pit shaft wall
            float offset = 0.008f;
            glColor3f(0.28f, 0.22f, 0.14f);
            glBegin(GL_QUADS);
            glVertex3f(ax + in_x * offset, rim_y - 0.10f, az + in_z * offset);
            glVertex3f(bx + in_x * offset, rim_y - 0.10f, bz + in_z * offset);
            glVertex3f(bx + in_x * offset, rim_y, bz + in_z * offset);
            glVertex3f(ax + in_x * offset, rim_y, az + in_z * offset);
            glEnd();
            glColor3f(0.03f, 0.03f, 0.04f);
        };

        drawPitWall(cell_x, cell_z - 1, min_x, min_z, max_x, min_z, 0.0f, 1.0f);
        drawPitWall(cell_x, cell_z + 1, max_x, max_z, min_x, max_z, 0.0f, -1.0f);
        drawPitWall(cell_x - 1, cell_z, min_x, max_z, min_x, min_z, 1.0f, 0.0f);
        drawPitWall(cell_x + 1, cell_z, max_x, min_z, max_x, max_z, -1.0f, 0.0f);

        glEnable(GL_TEXTURE_2D);
        glColor3f(1.0f, 1.0f, 1.0f);
        return;
    }

    float y_nw = cell.floor_height;
    float y_ne = cell.floor_height;
    float y_se = cell.floor_height;
    float y_sw = cell.floor_height;

    if (cell.type == CellType::water) {
        glNormal3f(0.0f, 1.0f, 0.0f);
    } else {
        y_nw = game_map.getSmoothCornerFloorHeight(cell_x, cell_z, cell.floor_height);
        y_ne = game_map.getSmoothCornerFloorHeight(cell_x + 1, cell_z, cell.floor_height);
        y_se = game_map.getSmoothCornerFloorHeight(cell_x + 1, cell_z + 1, cell.floor_height);
        y_sw = game_map.getSmoothCornerFloorHeight(cell_x, cell_z + 1, cell.floor_height);

        // compute smooth upward surface normal from averaged slopes along x and z
        float slope_x = ((y_ne - y_nw) + (y_se - y_sw)) * 0.5f;
        float slope_z = ((y_sw - y_nw) + (y_se - y_ne)) * 0.5f;
        glNormal3f(-slope_x, cell_size, -slope_z);
    }

    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f);
    glVertex3f(min_x, y_nw, min_z);
    glTexCoord2f(1.0f, 0.0f);
    glVertex3f(max_x, y_ne, min_z);
    glTexCoord2f(1.0f, 1.0f);
    glVertex3f(max_x, y_se, max_z);
    glTexCoord2f(0.0f, 1.0f);
    glVertex3f(min_x, y_sw, max_z);
    glEnd();

    // draw vertical step risers only at sharp cliffs and recessed water pool rims
    if (cell.type != CellType::pit_hole) {
        auto drawRiser = [&](int nx, int nz, float ax, float az, float bx, float bz, float y_a, float y_b, float norm_x, float norm_z) {
            if (game_map.isWall(nx, nz)) {
                return;
            }
            MapCell neighbor = game_map.getCell(nx, nz);
            if (neighbor.type == CellType::pit_hole) {
                return;
            }
            bool is_pool_rim = (neighbor.type == CellType::water && cell.type != CellType::water);
            bool is_cliff = (cell.floor_height - neighbor.floor_height > 1.25f);
            if (is_pool_rim || is_cliff) {
                glBegin(GL_QUADS);
                glNormal3f(norm_x, 0.0f, norm_z);
                glTexCoord2f(0.0f, 0.0f);
                glVertex3f(ax, neighbor.floor_height, az);
                glTexCoord2f(1.0f, 0.0f);
                glVertex3f(bx, neighbor.floor_height, bz);
                glTexCoord2f(1.0f, 0.5f);
                glVertex3f(bx, y_b, bz);
                glTexCoord2f(0.0f, 0.5f);
                glVertex3f(ax, y_a, az);
                glEnd();
            }
        };

        drawRiser(cell_x, cell_z - 1, min_x, min_z, max_x, min_z, y_nw, y_ne, 0.0f, -1.0f);
        drawRiser(cell_x, cell_z + 1, max_x, max_z, min_x, max_z, y_se, y_sw, 0.0f, 1.0f);
        drawRiser(cell_x - 1, cell_z, min_x, max_z, min_x, min_z, y_sw, y_nw, -1.0f, 0.0f);
        drawRiser(cell_x + 1, cell_z, max_x, min_z, max_x, max_z, y_ne, y_se, 1.0f, 0.0f);
    }
}

// void WorldRenderer::drawWaterSurfaces(...) const
// └── draws distance-culled translucent water planes in one blended pass with depth writes off
void WorldRenderer::drawWaterSurfaces(const GameMap &game_map, int min_x, int max_x, int min_z, int max_z) const {
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    // keep depth writes off so adjacent translucent water quads never clip or occlude each other
    glDepthMask(GL_FALSE);
    glColor4f(0.32f, 0.84f, 0.90f, 0.42f);

    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            MapCell cell = game_map.getCell(cell_x, cell_z);
            if (cell.type != CellType::water) {
                continue;
            }
            float tile_min_x = static_cast<float>(cell_x) * cell_size;
            float tile_max_x = tile_min_x + cell_size;
            float tile_min_z = static_cast<float>(cell_z) * cell_size;
            float tile_max_z = tile_min_z + cell_size;
            // place the water plane relative to the sunken pool floor
            float water_y = cell.floor_height + 0.22f;

            glVertex3f(tile_min_x, water_y, tile_min_z);
            glVertex3f(tile_max_x, water_y, tile_min_z);
            glVertex3f(tile_max_x, water_y, tile_max_z);
            glVertex3f(tile_min_x, water_y, tile_max_z);
        }
    }
    glEnd();

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
}

// void WorldRenderer::drawCeiling(const GameMap &game_map, int cell_x, int cell_z) const
// └── draws a smoothly connected ceiling quad averaged across shared corners
void WorldRenderer::drawCeiling(const GameMap &game_map, int cell_x, int cell_z) const {
    MapCell cell = game_map.getCell(cell_x, cell_z);
    float min_x = static_cast<float>(cell_x) * cell_size;
    float max_x = min_x + cell_size;
    float min_z = static_cast<float>(cell_z) * cell_size;
    float max_z = min_z + cell_size;

    float c_nw = game_map.getSmoothCornerCeilingHeight(cell_x, cell_z, cell.ceiling_height);
    float c_ne = game_map.getSmoothCornerCeilingHeight(cell_x + 1, cell_z, cell.ceiling_height);
    float c_se = game_map.getSmoothCornerCeilingHeight(cell_x + 1, cell_z + 1, cell.ceiling_height);
    float c_sw = game_map.getSmoothCornerCeilingHeight(cell_x, cell_z + 1, cell.ceiling_height);

    float slope_x = ((c_ne - c_nw) + (c_se - c_sw)) * 0.5f;
    float slope_z = ((c_sw - c_nw) + (c_se - c_ne)) * 0.5f;

    glBegin(GL_QUADS);
    glNormal3f(slope_x, -cell_size, slope_z);
    glTexCoord2f(0.0f, 0.0f);
    glVertex3f(min_x, c_nw, min_z);
    glTexCoord2f(1.0f, 0.0f);
    glVertex3f(max_x, c_ne, min_z);
    glTexCoord2f(1.0f, 1.0f);
    glVertex3f(max_x, c_se, max_z);
    glTexCoord2f(0.0f, 1.0f);
    glVertex3f(min_x, c_sw, max_z);
    glEnd();
}

// void WorldRenderer::drawCeilingDrops(const GameMap &game_map, int cell_x, int cell_z) const
// └── seals sharp vertical gaps between tall atriums and lower corridors using world-space wall uvs
void WorldRenderer::drawCeilingDrops(const GameMap &game_map, int cell_x, int cell_z) const {
    MapCell cell = game_map.getCell(cell_x, cell_z);
    float min_x = static_cast<float>(cell_x) * cell_size;
    float max_x = min_x + cell_size;
    float min_z = static_cast<float>(cell_z) * cell_size;
    float max_z = min_z + cell_size;
    const float wall_tile_scale = 3.0f;

    // seal only sharp ceiling drops (> 2.2f) because gentler slopes already blend smoothly
    auto drawDrop = [&](int nx, int nz, float ax, float az, int avx, int avz, float bx, float bz, int bvx, int bvz, float u_a, float u_b, float norm_x, float norm_z) {
        if (game_map.isWall(nx, nz)) {
            return;
        }
        MapCell neighbor = game_map.getCell(nx, nz);
        if (cell.ceiling_height - neighbor.ceiling_height > 2.2f) {
            float top_a = game_map.getSmoothCornerCeilingHeight(avx, avz, cell.ceiling_height);
            float top_b = game_map.getSmoothCornerCeilingHeight(bvx, bvz, cell.ceiling_height);
            float bot_a = game_map.getSmoothCornerCeilingHeight(avx, avz, neighbor.ceiling_height);
            float bot_b = game_map.getSmoothCornerCeilingHeight(bvx, bvz, neighbor.ceiling_height);
            glBegin(GL_QUADS);
            glNormal3f(norm_x, 0.0f, norm_z);
            glTexCoord2f(u_a, bot_a / wall_tile_scale);
            glVertex3f(ax, bot_a, az);
            glTexCoord2f(u_b, bot_b / wall_tile_scale);
            glVertex3f(bx, bot_b, bz);
            glTexCoord2f(u_b, top_b / wall_tile_scale);
            glVertex3f(bx, top_b, bz);
            glTexCoord2f(u_a, top_a / wall_tile_scale);
            glVertex3f(ax, top_a, az);
            glEnd();
        }
    };

    drawDrop(cell_x, cell_z - 1, min_x, min_z, cell_x, cell_z, max_x, min_z, cell_x + 1, cell_z, min_x / wall_tile_scale, max_x / wall_tile_scale, 0.0f, 1.0f);
    drawDrop(cell_x, cell_z + 1, max_x, max_z, cell_x + 1, cell_z + 1, min_x, max_z, cell_x, cell_z + 1, max_x / wall_tile_scale, min_x / wall_tile_scale, 0.0f, -1.0f);
    drawDrop(cell_x - 1, cell_z, min_x, max_z, cell_x, cell_z + 1, min_x, min_z, cell_x, cell_z, max_z / wall_tile_scale, min_z / wall_tile_scale, 1.0f, 0.0f);
    drawDrop(cell_x + 1, cell_z, max_x, min_z, cell_x + 1, cell_z, max_x, max_z, cell_x + 1, cell_z + 1, min_z / wall_tile_scale, max_z / wall_tile_scale, -1.0f, 0.0f);
}

// void WorldRenderer::drawWallFaces(const GameMap &game_map, int cell_x, int cell_z) const
// └── draws exposed wall sides with continuous world-space uvs so walls never seam or skew
void WorldRenderer::drawWallFaces(const GameMap &game_map, int cell_x, int cell_z) const {
    float min_x = static_cast<float>(cell_x) * cell_size;
    float max_x = min_x + cell_size;
    float min_z = static_cast<float>(cell_z) * cell_size;
    float max_z = min_z + cell_size;
    // shared world-space tile size so walls repeat seamlessly across all heights and neighbors
    const float wall_tile_scale = 3.0f;

    float u_min_x = min_x / wall_tile_scale;
    float u_max_x = max_x / wall_tile_scale;
    float u_min_z = min_z / wall_tile_scale;
    float u_max_z = max_z / wall_tile_scale;

    // north face (facing negative z)
    if (!game_map.isWall(cell_x, cell_z - 1)) {
        MapCell neighbor = game_map.getCell(cell_x, cell_z - 1);
        float bottom_a = (neighbor.type == CellType::pit_hole) ? -10.0f
            : (neighbor.type == CellType::water ? neighbor.floor_height - 0.05f : game_map.getSmoothCornerFloorHeight(cell_x, cell_z, neighbor.floor_height) - 0.05f);
        float bottom_b = (neighbor.type == CellType::pit_hole) ? -10.0f
            : (neighbor.type == CellType::water ? neighbor.floor_height - 0.05f : game_map.getSmoothCornerFloorHeight(cell_x + 1, cell_z, neighbor.floor_height) - 0.05f);
        float top_a = game_map.getSmoothCornerCeilingHeight(cell_x, cell_z, neighbor.ceiling_height) + 0.05f;
        float top_b = game_map.getSmoothCornerCeilingHeight(cell_x + 1, cell_z, neighbor.ceiling_height) + 0.05f;
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, -1.0f);
        glTexCoord2f(u_min_x, bottom_a / wall_tile_scale);
        glVertex3f(min_x, bottom_a, min_z);
        glTexCoord2f(u_max_x, bottom_b / wall_tile_scale);
        glVertex3f(max_x, bottom_b, min_z);
        glTexCoord2f(u_max_x, top_b / wall_tile_scale);
        glVertex3f(max_x, top_b, min_z);
        glTexCoord2f(u_min_x, top_a / wall_tile_scale);
        glVertex3f(min_x, top_a, min_z);
        glEnd();
    }

    // south face (facing positive z)
    if (!game_map.isWall(cell_x, cell_z + 1)) {
        MapCell neighbor = game_map.getCell(cell_x, cell_z + 1);
        float bottom_a = (neighbor.type == CellType::pit_hole) ? -10.0f
            : (neighbor.type == CellType::water ? neighbor.floor_height - 0.05f : game_map.getSmoothCornerFloorHeight(cell_x + 1, cell_z + 1, neighbor.floor_height) - 0.05f);
        float bottom_b = (neighbor.type == CellType::pit_hole) ? -10.0f
            : (neighbor.type == CellType::water ? neighbor.floor_height - 0.05f : game_map.getSmoothCornerFloorHeight(cell_x, cell_z + 1, neighbor.floor_height) - 0.05f);
        float top_a = game_map.getSmoothCornerCeilingHeight(cell_x + 1, cell_z + 1, neighbor.ceiling_height) + 0.05f;
        float top_b = game_map.getSmoothCornerCeilingHeight(cell_x, cell_z + 1, neighbor.ceiling_height) + 0.05f;
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, 1.0f);
        glTexCoord2f(u_max_x, bottom_a / wall_tile_scale);
        glVertex3f(max_x, bottom_a, max_z);
        glTexCoord2f(u_min_x, bottom_b / wall_tile_scale);
        glVertex3f(min_x, bottom_b, max_z);
        glTexCoord2f(u_min_x, top_b / wall_tile_scale);
        glVertex3f(min_x, top_b, max_z);
        glTexCoord2f(u_max_x, top_a / wall_tile_scale);
        glVertex3f(max_x, top_a, max_z);
        glEnd();
    }

    // west face (facing negative x)
    if (!game_map.isWall(cell_x - 1, cell_z)) {
        MapCell neighbor = game_map.getCell(cell_x - 1, cell_z);
        float bottom_a = (neighbor.type == CellType::pit_hole) ? -10.0f
            : (neighbor.type == CellType::water ? neighbor.floor_height - 0.05f : game_map.getSmoothCornerFloorHeight(cell_x, cell_z + 1, neighbor.floor_height) - 0.05f);
        float bottom_b = (neighbor.type == CellType::pit_hole) ? -10.0f
            : (neighbor.type == CellType::water ? neighbor.floor_height - 0.05f : game_map.getSmoothCornerFloorHeight(cell_x, cell_z, neighbor.floor_height) - 0.05f);
        float top_a = game_map.getSmoothCornerCeilingHeight(cell_x, cell_z + 1, neighbor.ceiling_height) + 0.05f;
        float top_b = game_map.getSmoothCornerCeilingHeight(cell_x, cell_z, neighbor.ceiling_height) + 0.05f;
        glBegin(GL_QUADS);
        glNormal3f(-1.0f, 0.0f, 0.0f);
        glTexCoord2f(u_max_z, bottom_a / wall_tile_scale);
        glVertex3f(min_x, bottom_a, max_z);
        glTexCoord2f(u_min_z, bottom_b / wall_tile_scale);
        glVertex3f(min_x, bottom_b, min_z);
        glTexCoord2f(u_min_z, top_b / wall_tile_scale);
        glVertex3f(min_x, top_b, min_z);
        glTexCoord2f(u_max_z, top_a / wall_tile_scale);
        glVertex3f(min_x, top_a, max_z);
        glEnd();
    }

    // east face (facing positive x)
    if (!game_map.isWall(cell_x + 1, cell_z)) {
        MapCell neighbor = game_map.getCell(cell_x + 1, cell_z);
        float bottom_a = (neighbor.type == CellType::pit_hole) ? -10.0f
            : (neighbor.type == CellType::water ? neighbor.floor_height - 0.05f : game_map.getSmoothCornerFloorHeight(cell_x + 1, cell_z, neighbor.floor_height) - 0.05f);
        float bottom_b = (neighbor.type == CellType::pit_hole) ? -10.0f
            : (neighbor.type == CellType::water ? neighbor.floor_height - 0.05f : game_map.getSmoothCornerFloorHeight(cell_x + 1, cell_z + 1, neighbor.floor_height) - 0.05f);
        float top_a = game_map.getSmoothCornerCeilingHeight(cell_x + 1, cell_z, neighbor.ceiling_height) + 0.05f;
        float top_b = game_map.getSmoothCornerCeilingHeight(cell_x + 1, cell_z + 1, neighbor.ceiling_height) + 0.05f;
        glBegin(GL_QUADS);
        glNormal3f(1.0f, 0.0f, 0.0f);
        glTexCoord2f(u_min_z, bottom_a / wall_tile_scale);
        glVertex3f(max_x, bottom_a, min_z);
        glTexCoord2f(u_max_z, bottom_b / wall_tile_scale);
        glVertex3f(max_x, bottom_b, max_z);
        glTexCoord2f(u_max_z, top_b / wall_tile_scale);
        glVertex3f(max_x, top_b, max_z);
        glTexCoord2f(u_min_z, top_a / wall_tile_scale);
        glVertex3f(max_x, top_a, min_z);
        glEnd();
    }
}

// void WorldRenderer::drawExitPortal(const GameMap &game_map, int cell_x, int cell_z) const
// └── draws a glowing cyan floor pad and subtle beacon marking the level exit
void WorldRenderer::drawExitPortal(const GameMap &game_map, int cell_x, int cell_z) const {
    MapCell cell = game_map.getCell(cell_x, cell_z);
    float center_x = (static_cast<float>(cell_x) + 0.5f) * cell_size;
    float center_z = (static_cast<float>(cell_z) + 0.5f) * cell_size;
    float floor_y = cell.floor_height + 0.03f;
    float pad_half = cell_size * 0.35f;

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glColor4f(0.3f, 0.95f, 0.85f, 0.85f);
    glBegin(GL_QUADS);
    glVertex3f(center_x - pad_half, floor_y, center_z - pad_half);
    glVertex3f(center_x + pad_half, floor_y, center_z - pad_half);
    glVertex3f(center_x + pad_half, floor_y, center_z + pad_half);
    glVertex3f(center_x - pad_half, floor_y, center_z + pad_half);
    glEnd();

    glColor4f(0.45f, 1.0f, 0.9f, 0.2f);
    glBegin(GL_QUADS);
    glVertex3f(center_x - 0.15f, floor_y, center_z);
    glVertex3f(center_x + 0.15f, floor_y, center_z);
    glVertex3f(center_x + 0.15f, cell.ceiling_height, center_z);
    glVertex3f(center_x - 0.15f, cell.ceiling_height, center_z);
    glEnd();

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}
