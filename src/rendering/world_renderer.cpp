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
    gluPerspective(70.0, static_cast<double>(window_width) / static_cast<double>(window_height), 0.1, 180.0);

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

    // pass 3: stacked balcony ledges, guardrails, and floor strip lights in open multi-story atriums
    drawAtriumBalconies(game_map, min_x, max_x, min_z, max_z);

    // pass 4: translucent water surfaces drawn after all opaque geometry with depth writes off
    drawWaterSurfaces(game_map, min_x, max_x, min_z, max_z);

    // pass 5: glowing exit portal marker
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

        auto drawPitWall = [&](int nx, int nz, float ax, float az, float bx, float bz) {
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

            // subtle dark warning rim along the top lip of the hole
            glColor3f(0.28f, 0.22f, 0.14f);
            glBegin(GL_QUADS);
            glVertex3f(ax, rim_y - 0.08f, az);
            glVertex3f(bx, rim_y - 0.08f, bz);
            glVertex3f(bx, rim_y, bz);
            glVertex3f(ax, rim_y, az);
            glEnd();
            glColor3f(0.03f, 0.03f, 0.04f);
        };

        drawPitWall(cell_x, cell_z - 1, min_x, min_z, max_x, min_z);
        drawPitWall(cell_x, cell_z + 1, max_x, max_z, min_x, max_z);
        drawPitWall(cell_x - 1, cell_z, min_x, max_z, min_x, min_z);
        drawPitWall(cell_x + 1, cell_z, max_x, min_z, max_x, max_z);

        glEnable(GL_TEXTURE_2D);
        glColor3f(1.0f, 1.0f, 1.0f);
        return;
    }

    float delta_h = cell.ramp_target_height - cell.floor_height;
    float y_nw = cell.floor_height;
    float y_ne = cell.floor_height;
    float y_se = cell.floor_height;
    float y_sw = cell.floor_height;

    if (cell.type == CellType::ramp_north) {
        y_nw += delta_h;
        y_ne += delta_h;
        glNormal3f(0.0f, 0.92f, 0.38f);
    } else if (cell.type == CellType::ramp_south) {
        y_sw += delta_h;
        y_se += delta_h;
        glNormal3f(0.0f, 0.92f, -0.38f);
    } else if (cell.type == CellType::ramp_east) {
        y_ne += delta_h;
        y_se += delta_h;
        glNormal3f(-0.38f, 0.92f, 0.0f);
    } else if (cell.type == CellType::ramp_west) {
        y_nw += delta_h;
        y_sw += delta_h;
        glNormal3f(0.38f, 0.92f, 0.0f);
    } else {
        glNormal3f(0.0f, 1.0f, 0.0f);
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

    // draw triangular side skirts on ramps so lower neighbors never peek underneath
    bool is_ramp = (cell.type == CellType::ramp_north || cell.type == CellType::ramp_south
        || cell.type == CellType::ramp_east || cell.type == CellType::ramp_west);
    if (is_ramp) {
        if (!game_map.isWall(cell_x - 1, cell_z) && game_map.getCell(cell_x - 1, cell_z).floor_height < cell.floor_height + 0.05f) {
            glBegin(GL_TRIANGLES);
            glNormal3f(-1.0f, 0.0f, 0.0f);
            glTexCoord2f(0.0f, 0.0f);
            glVertex3f(min_x, cell.floor_height, min_z);
            glTexCoord2f(1.0f, 0.0f);
            glVertex3f(min_x, cell.floor_height, max_z);
            glTexCoord2f(0.5f, 0.5f);
            glVertex3f(min_x, std::max(y_nw, y_sw), y_nw > y_sw ? min_z : max_z);
            glEnd();
        }
        if (!game_map.isWall(cell_x + 1, cell_z) && game_map.getCell(cell_x + 1, cell_z).floor_height < cell.floor_height + 0.05f) {
            glBegin(GL_TRIANGLES);
            glNormal3f(1.0f, 0.0f, 0.0f);
            glTexCoord2f(0.0f, 0.0f);
            glVertex3f(max_x, cell.floor_height, max_z);
            glTexCoord2f(1.0f, 0.0f);
            glVertex3f(max_x, cell.floor_height, min_z);
            glTexCoord2f(0.5f, 0.5f);
            glVertex3f(max_x, std::max(y_ne, y_se), y_ne > y_se ? min_z : max_z);
            glEnd();
        }
        // north and south triangular skirts for east/west ramps
        if (!game_map.isWall(cell_x, cell_z - 1) && game_map.getCell(cell_x, cell_z - 1).floor_height < cell.floor_height + 0.05f) {
            glBegin(GL_TRIANGLES);
            glNormal3f(0.0f, 0.0f, -1.0f);
            glTexCoord2f(0.0f, 0.0f);
            glVertex3f(min_x, cell.floor_height, min_z);
            glTexCoord2f(1.0f, 0.0f);
            glVertex3f(max_x, cell.floor_height, min_z);
            glTexCoord2f(0.5f, 0.5f);
            glVertex3f(y_ne > y_nw ? max_x : min_x, std::max(y_nw, y_ne), min_z);
            glEnd();
        }
        if (!game_map.isWall(cell_x, cell_z + 1) && game_map.getCell(cell_x, cell_z + 1).floor_height < cell.floor_height + 0.05f) {
            glBegin(GL_TRIANGLES);
            glNormal3f(0.0f, 0.0f, 1.0f);
            glTexCoord2f(0.0f, 0.0f);
            glVertex3f(max_x, cell.floor_height, max_z);
            glTexCoord2f(1.0f, 0.0f);
            glVertex3f(min_x, cell.floor_height, max_z);
            glTexCoord2f(0.5f, 0.5f);
            glVertex3f(y_se > y_sw ? max_x : min_x, std::max(y_sw, y_se), max_z);
            glEnd();
        }
    }

    // draw vertical step risers where an elevated cell borders a lower open tile
    if (cell.type != CellType::pit_hole) {
        auto drawRiser = [&](int nx, int nz, float ax, float az, float bx, float bz, float norm_x, float norm_z) {
            if (game_map.isWall(nx, nz)) {
                return;
            }
            MapCell neighbor = game_map.getCell(nx, nz);
            if (neighbor.type == CellType::pit_hole
                || neighbor.type == CellType::ramp_north || neighbor.type == CellType::ramp_south
                || neighbor.type == CellType::ramp_east || neighbor.type == CellType::ramp_west) {
                return;
            }
            if (neighbor.floor_height < cell.floor_height - 0.04f) {
                glBegin(GL_QUADS);
                glNormal3f(norm_x, 0.0f, norm_z);
                glTexCoord2f(0.0f, 0.0f);
                glVertex3f(ax, neighbor.floor_height, az);
                glTexCoord2f(1.0f, 0.0f);
                glVertex3f(bx, neighbor.floor_height, bz);
                glTexCoord2f(1.0f, 0.5f);
                glVertex3f(bx, cell.floor_height, bz);
                glTexCoord2f(0.0f, 0.5f);
                glVertex3f(ax, cell.floor_height, az);
                glEnd();
            }
        };

        drawRiser(cell_x, cell_z - 1, min_x, min_z, max_x, min_z, 0.0f, -1.0f);
        drawRiser(cell_x, cell_z + 1, max_x, max_z, min_x, max_z, 0.0f, 1.0f);
        drawRiser(cell_x - 1, cell_z, min_x, max_z, min_x, min_z, -1.0f, 0.0f);
        drawRiser(cell_x + 1, cell_z, max_x, min_z, max_x, max_z, 1.0f, 0.0f);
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
// └── draws the horizontal ceiling quad for a single non-wall cell
void WorldRenderer::drawCeiling(const GameMap &game_map, int cell_x, int cell_z) const {
    MapCell cell = game_map.getCell(cell_x, cell_z);
    float min_x = static_cast<float>(cell_x) * cell_size;
    float max_x = min_x + cell_size;
    float min_z = static_cast<float>(cell_z) * cell_size;
    float max_z = min_z + cell_size;
    float top_y = cell.ceiling_height;

    glBegin(GL_QUADS);
    glNormal3f(0.0f, -1.0f, 0.0f);
    glTexCoord2f(0.0f, 0.0f);
    glVertex3f(min_x, top_y, min_z);
    glTexCoord2f(1.0f, 0.0f);
    glVertex3f(max_x, top_y, min_z);
    glTexCoord2f(1.0f, 1.0f);
    glVertex3f(max_x, top_y, max_z);
    glTexCoord2f(0.0f, 1.0f);
    glVertex3f(min_x, top_y, max_z);
    glEnd();
}

// void WorldRenderer::drawCeilingDrops(const GameMap &game_map, int cell_x, int cell_z) const
// └── seals vertical gaps between tall rooms/atriums and lower corridors using wall textures
void WorldRenderer::drawCeilingDrops(const GameMap &game_map, int cell_x, int cell_z) const {
    MapCell cell = game_map.getCell(cell_x, cell_z);
    float min_x = static_cast<float>(cell_x) * cell_size;
    float max_x = min_x + cell_size;
    float min_z = static_cast<float>(cell_z) * cell_size;
    float max_z = min_z + cell_size;
    float top_y = cell.ceiling_height;

    // seal vertical ceiling step between tall atrium/room and lower adjacent corridor
    auto drawDrop = [&](int nx, int nz, float ax, float az, float bx, float bz, float norm_x, float norm_z) {
        if (game_map.isWall(nx, nz)) {
            return;
        }
        MapCell neighbor = game_map.getCell(nx, nz);
        if (neighbor.ceiling_height < top_y - 0.05f) {
            float drop_span = top_y - neighbor.ceiling_height;
            float max_v = drop_span > wall_height * 1.4f ? drop_span / wall_height : 0.5f;
            glBegin(GL_QUADS);
            glNormal3f(norm_x, 0.0f, norm_z);
            glTexCoord2f(0.0f, 0.0f);
            glVertex3f(ax, neighbor.ceiling_height, az);
            glTexCoord2f(1.0f, 0.0f);
            glVertex3f(bx, neighbor.ceiling_height, bz);
            glTexCoord2f(1.0f, max_v);
            glVertex3f(bx, top_y, bz);
            glTexCoord2f(0.0f, max_v);
            glVertex3f(ax, top_y, az);
            glEnd();
        }
    };

    drawDrop(cell_x, cell_z - 1, min_x, min_z, max_x, min_z, 0.0f, 1.0f);
    drawDrop(cell_x, cell_z + 1, max_x, max_z, min_x, max_z, 0.0f, -1.0f);
    drawDrop(cell_x - 1, cell_z, min_x, max_z, min_x, min_z, 1.0f, 0.0f);
    drawDrop(cell_x + 1, cell_z, max_x, min_z, max_x, max_z, -1.0f, 0.0f);
}

// void WorldRenderer::drawAtriumBalconies(...) const
// └── draws projecting upper-floor slabs, guardrails, and glowing strips along atrium walls
void WorldRenderer::drawAtriumBalconies(const GameMap &game_map, int min_x, int max_x, int min_z, int max_z) const {
    const MapTheme &theme = game_map.getActiveTheme();
    const float slab_depth = 0.62f;
    const float slab_thickness = 0.16f;
    const float rail_height = 0.58f;

    float slab_r = theme.ambient_color[0] * 1.35f + 0.22f;
    float slab_g = theme.ambient_color[1] * 1.35f + 0.22f;
    float slab_b = theme.ambient_color[2] * 1.35f + 0.22f;

    float rail_r = slab_r * 0.68f;
    float rail_g = slab_g * 0.68f;
    float rail_b = slab_b * 0.68f;

    auto drawEdgeBalcony = [&](float x1, float z1, float x2, float z2, float in_x, float in_z, float y_base) {
        float ox1 = x1 + in_x * slab_depth;
        float oz1 = z1 + in_z * slab_depth;
        float ox2 = x2 + in_x * slab_depth;
        float oz2 = z2 + in_z * slab_depth;
        float y_top = y_base + slab_thickness;
        float y_rail = y_top + rail_height;

        // balcony slab underside, top, and outer lip
        glColor3f(slab_r, slab_g, slab_b);
        glBegin(GL_QUADS);
        // underside (clearly visible when looking up from below)
        glNormal3f(0.0f, -1.0f, 0.0f);
        glVertex3f(x1, y_base, z1);
        glVertex3f(x2, y_base, z2);
        glVertex3f(ox2, y_base, oz2);
        glVertex3f(ox1, y_base, oz1);

        // top deck surface
        glNormal3f(0.0f, 1.0f, 0.0f);
        glVertex3f(x1, y_top, z1);
        glVertex3f(ox1, y_top, oz1);
        glVertex3f(ox2, y_top, oz2);
        glVertex3f(x2, y_top, z2);

        // outer fascia face
        glNormal3f(in_x, 0.0f, in_z);
        glVertex3f(ox1, y_base, oz1);
        glVertex3f(ox2, y_base, oz2);
        glVertex3f(ox2, y_top, oz2);
        glVertex3f(ox1, y_top, oz1);

        // solid end caps so balconies never look hollow where an atrium meets a low corridor
        glVertex3f(x1, y_base, z1);
        glVertex3f(ox1, y_base, oz1);
        glVertex3f(ox1, y_top, oz1);
        glVertex3f(x1, y_top, z1);

        glVertex3f(x2, y_base, z2);
        glVertex3f(x2, y_top, z2);
        glVertex3f(ox2, y_top, oz2);
        glVertex3f(ox2, y_base, oz2);
        glEnd();

        // parapet / guardrail wall marking each stacked story
        glColor3f(rail_r, rail_g, rail_b);
        glBegin(GL_QUADS);
        glNormal3f(in_x, 0.0f, in_z);
        glVertex3f(ox1, y_top, oz1);
        glVertex3f(ox2, y_top, oz2);
        glVertex3f(ox2, y_rail, oz2);
        glVertex3f(ox1, y_rail, oz1);
        // top handrail cap so balcony parapets look finished from upper floors too
        glNormal3f(0.0f, 1.0f, 0.0f);
        float cap_x1 = ox1 - in_x * 0.09f;
        float cap_z1 = oz1 - in_z * 0.09f;
        float cap_x2 = ox2 - in_x * 0.09f;
        float cap_z2 = oz2 - in_z * 0.09f;
        glVertex3f(cap_x1, y_rail, cap_z1);
        glVertex3f(ox1, y_rail, oz1);
        glVertex3f(ox2, y_rail, oz2);
        glVertex3f(cap_x2, y_rail, cap_z2);
        glEnd();

        // subtle recessed light strip under each floor edge so every tier reads clearly overhead
        glDisable(GL_LIGHTING);
        glColor3f(theme.mini_light_color[0] * 0.9f, theme.mini_light_color[1] * 0.9f, theme.mini_light_color[2] * 0.9f);
        float lx1 = x1 + in_x * (slab_depth * 0.72f);
        float lz1 = z1 + in_z * (slab_depth * 0.72f);
        float lx2 = x2 + in_x * (slab_depth * 0.72f);
        float lz2 = z2 + in_z * (slab_depth * 0.72f);
        float ly = y_base - 0.015f;
        glBegin(GL_QUADS);
        glVertex3f(lx1, ly, lz1);
        glVertex3f(lx2, ly, lz2);
        glVertex3f(ox2, ly, oz2);
        glVertex3f(ox1, ly, oz1);
        glEnd();
        glEnable(GL_LIGHTING);
    };

    for (int cell_z = min_z; cell_z <= max_z; cell_z++) {
        for (int cell_x = min_x; cell_x <= max_x; cell_x++) {
            MapCell cell = game_map.getCell(cell_x, cell_z);
            if (cell.type == CellType::wall || cell.visible_upper_floors < 2) {
                continue;
            }

            bool wall_north = game_map.isWall(cell_x, cell_z - 1);
            bool wall_south = game_map.isWall(cell_x, cell_z + 1);
            bool wall_west = game_map.isWall(cell_x - 1, cell_z);
            bool wall_east = game_map.isWall(cell_x + 1, cell_z);
            if (!wall_north && !wall_south && !wall_west && !wall_east) {
                continue;
            }

            float tile_min_x = static_cast<float>(cell_x) * cell_size;
            float tile_max_x = tile_min_x + cell_size;
            float tile_min_z = static_cast<float>(cell_z) * cell_size;
            float tile_max_z = tile_min_z + cell_size;

            for (int tier = 1; tier < cell.visible_upper_floors; tier++) {
                float tier_y = cell.floor_height + static_cast<float>(tier) * story_height;
                if (tier_y >= cell.ceiling_height - 0.5f) {
                    break;
                }
                if (wall_north) {
                    drawEdgeBalcony(tile_min_x, tile_min_z, tile_max_x, tile_min_z, 0.0f, 1.0f, tier_y);
                }
                if (wall_south) {
                    drawEdgeBalcony(tile_max_x, tile_max_z, tile_min_x, tile_max_z, 0.0f, -1.0f, tier_y);
                }
                if (wall_west) {
                    drawEdgeBalcony(tile_min_x, tile_max_z, tile_min_x, tile_min_z, 1.0f, 0.0f, tier_y);
                }
                if (wall_east) {
                    drawEdgeBalcony(tile_max_x, tile_min_z, tile_max_x, tile_max_z, -1.0f, 0.0f, tier_y);
                }
            }
        }
    }

    glColor3f(1.0f, 1.0f, 1.0f);
}

// void WorldRenderer::drawWallFaces(const GameMap &game_map, int cell_x, int cell_z) const
// └── draws exposed wall sides, tiling textures vertically on multi-story atrium walls
void WorldRenderer::drawWallFaces(const GameMap &game_map, int cell_x, int cell_z) const {
    float min_x = static_cast<float>(cell_x) * cell_size;
    float max_x = min_x + cell_size;
    float min_z = static_cast<float>(cell_z) * cell_size;
    float max_z = min_z + cell_size;

    auto computeTopUv = [](float bottom_y, float top_y) -> float {
        float wall_span = top_y - bottom_y;
        // tile textures cleanly per story on tall walls while keeping single-story walls un-wrapped
        return wall_span > wall_height * 1.4f ? wall_span / wall_height : 1.0f;
    };

    // north face (facing negative z)
    if (!game_map.isWall(cell_x, cell_z - 1)) {
        MapCell neighbor = game_map.getCell(cell_x, cell_z - 1);
        float bottom_y = std::min(0.0f, neighbor.floor_height - 0.1f);
        float top_y = neighbor.ceiling_height;
        float top_v = computeTopUv(bottom_y, top_y);
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, -1.0f);
        glTexCoord2f(0.0f, 0.0f);
        glVertex3f(min_x, bottom_y, min_z);
        glTexCoord2f(1.0f, 0.0f);
        glVertex3f(max_x, bottom_y, min_z);
        glTexCoord2f(1.0f, top_v);
        glVertex3f(max_x, top_y, min_z);
        glTexCoord2f(0.0f, top_v);
        glVertex3f(min_x, top_y, min_z);
        glEnd();
    }

    // south face (facing positive z)
    if (!game_map.isWall(cell_x, cell_z + 1)) {
        MapCell neighbor = game_map.getCell(cell_x, cell_z + 1);
        float bottom_y = std::min(0.0f, neighbor.floor_height - 0.1f);
        float top_y = neighbor.ceiling_height;
        float top_v = computeTopUv(bottom_y, top_y);
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, 1.0f);
        glTexCoord2f(0.0f, 0.0f);
        glVertex3f(max_x, bottom_y, max_z);
        glTexCoord2f(1.0f, 0.0f);
        glVertex3f(min_x, bottom_y, max_z);
        glTexCoord2f(1.0f, top_v);
        glVertex3f(min_x, top_y, max_z);
        glTexCoord2f(0.0f, top_v);
        glVertex3f(max_x, top_y, max_z);
        glEnd();
    }

    // west face (facing negative x)
    if (!game_map.isWall(cell_x - 1, cell_z)) {
        MapCell neighbor = game_map.getCell(cell_x - 1, cell_z);
        float bottom_y = std::min(0.0f, neighbor.floor_height - 0.1f);
        float top_y = neighbor.ceiling_height;
        float top_v = computeTopUv(bottom_y, top_y);
        glBegin(GL_QUADS);
        glNormal3f(-1.0f, 0.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f);
        glVertex3f(min_x, bottom_y, max_z);
        glTexCoord2f(1.0f, 0.0f);
        glVertex3f(min_x, bottom_y, min_z);
        glTexCoord2f(1.0f, top_v);
        glVertex3f(min_x, top_y, min_z);
        glTexCoord2f(0.0f, top_v);
        glVertex3f(min_x, top_y, max_z);
        glEnd();
    }

    // east face (facing positive x)
    if (!game_map.isWall(cell_x + 1, cell_z)) {
        MapCell neighbor = game_map.getCell(cell_x + 1, cell_z);
        float bottom_y = std::min(0.0f, neighbor.floor_height - 0.1f);
        float top_y = neighbor.ceiling_height;
        float top_v = computeTopUv(bottom_y, top_y);
        glBegin(GL_QUADS);
        glNormal3f(1.0f, 0.0f, 0.0f);
        glTexCoord2f(0.0f, 0.0f);
        glVertex3f(max_x, bottom_y, min_z);
        glTexCoord2f(1.0f, 0.0f);
        glVertex3f(max_x, bottom_y, max_z);
        glTexCoord2f(1.0f, top_v);
        glVertex3f(max_x, top_y, max_z);
        glTexCoord2f(0.0f, top_v);
        glVertex3f(max_x, top_y, min_z);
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
