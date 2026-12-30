#include "world/prop_manager.h"

#include "entities/player.h"
#include "rendering/primitive_mesh.h"

// management methods

// void PropManager::clear()
// └── removes all placed props before building a new map
void PropManager::clear() {
    props.clear();
}

// void PropManager::addProp(const WorldProp &prop)
// └── appends one prop instance to the current map
void PropManager::addProp(const WorldProp &prop) {
    props.push_back(prop);
}

// query and collision methods

// bool PropManager::isBlockedByProp(float world_x, float world_z, float entity_radius) const
// └── checks circular horizontal overlap against all solid props
bool PropManager::isBlockedByProp(float world_x, float world_z, float entity_radius) const {
    for (const WorldProp &prop : props) {
        float combined = prop.radius + entity_radius;
        float delta_x = world_x - prop.pos_x;
        float delta_z = world_z - prop.pos_z;
        if (delta_x * delta_x + delta_z * delta_z < combined * combined) {
            return true;
        }
    }
    return false;
}

// int PropManager::getPropCount() const
// └── returns the total number of props placed in the current map
int PropManager::getPropCount() const {
    return static_cast<int>(props.size());
}

// const std::vector<WorldProp> &PropManager::getProps() const
// └── exposes props read-only for minimap drawing
const std::vector<WorldProp> &PropManager::getProps() const {
    return props;
}

// rendering method

// void PropManager::drawAll(GLuint wall_texture, const Player &player) const
// └── renders distance-culled props near the player for smooth 10x map framerates
void PropManager::drawAll(GLuint wall_texture, const Player &player) const {
    float max_dist = static_cast<float>(render_view_radius_cells) * cell_size;
    float max_dist_sq = max_dist * max_dist;

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, wall_texture);

    for (const WorldProp &prop : props) {
        float delta_x = prop.pos_x - player.getX();
        float delta_z = prop.pos_z - player.getZ();
        if (delta_x * delta_x + delta_z * delta_z > max_dist_sq) {
            continue;
        }
        if (prop.type == PropType::office_pillar) {
            drawOfficePillar(prop);
        } else if (prop.type == PropType::garage_pillar) {
            drawGaragePillar(prop);
        }
    }

    glDisable(GL_TEXTURE_2D);
}

// private rendering helper

// void PropManager::drawOfficePillar(const WorldProp &prop) const
// └── draws a textured square office column with a dark baseboard and ceiling trim
void PropManager::drawOfficePillar(const WorldProp &prop) const {
    float half = prop.radius;
    float bottom_y = prop.pos_y;
    float top_y = prop.pos_y + prop.height;
    // match world-space wall tile density so pillars stay seamless at any ceiling height
    const float wall_tile_scale = 3.0f;
    float v_bot = bottom_y / wall_tile_scale;
    float v_top = top_y / wall_tile_scale;
    float u_span = (half * 2.0f) / wall_tile_scale;

    // main textured shaft
    glColor3f(0.95f, 0.93f, 0.85f);
    glBegin(GL_QUADS);
    // north face
    glNormal3f(0.0f, 0.0f, -1.0f);
    glTexCoord2f(0.0f, v_bot);
    glVertex3f(prop.pos_x - half, bottom_y, prop.pos_z - half);
    glTexCoord2f(u_span, v_bot);
    glVertex3f(prop.pos_x + half, bottom_y, prop.pos_z - half);
    glTexCoord2f(u_span, v_top);
    glVertex3f(prop.pos_x + half, top_y, prop.pos_z - half);
    glTexCoord2f(0.0f, v_top);
    glVertex3f(prop.pos_x - half, top_y, prop.pos_z - half);

    // south face
    glNormal3f(0.0f, 0.0f, 1.0f);
    glTexCoord2f(0.0f, v_bot);
    glVertex3f(prop.pos_x + half, bottom_y, prop.pos_z + half);
    glTexCoord2f(u_span, v_bot);
    glVertex3f(prop.pos_x - half, bottom_y, prop.pos_z + half);
    glTexCoord2f(u_span, v_top);
    glVertex3f(prop.pos_x - half, top_y, prop.pos_z + half);
    glTexCoord2f(0.0f, v_top);
    glVertex3f(prop.pos_x + half, top_y, prop.pos_z + half);

    // west face
    glNormal3f(-1.0f, 0.0f, 0.0f);
    glTexCoord2f(0.0f, v_bot);
    glVertex3f(prop.pos_x - half, bottom_y, prop.pos_z + half);
    glTexCoord2f(u_span, v_bot);
    glVertex3f(prop.pos_x - half, bottom_y, prop.pos_z - half);
    glTexCoord2f(u_span, v_top);
    glVertex3f(prop.pos_x - half, top_y, prop.pos_z - half);
    glTexCoord2f(0.0f, v_top);
    glVertex3f(prop.pos_x - half, top_y, prop.pos_z + half);

    // east face
    glNormal3f(1.0f, 0.0f, 0.0f);
    glTexCoord2f(0.0f, v_bot);
    glVertex3f(prop.pos_x + half, bottom_y, prop.pos_z - half);
    glTexCoord2f(u_span, v_bot);
    glVertex3f(prop.pos_x + half, bottom_y, prop.pos_z + half);
    glTexCoord2f(u_span, v_top);
    glVertex3f(prop.pos_x + half, top_y, prop.pos_z + half);
    glTexCoord2f(0.0f, v_top);
    glVertex3f(prop.pos_x + half, top_y, prop.pos_z - half);
    glEnd();

    // dark baseboard trim around the bottom of the column
    glDisable(GL_TEXTURE_2D);
    glColor3f(0.28f, 0.24f, 0.17f);
    glPushMatrix();
    glTranslatef(prop.pos_x, bottom_y + 0.08f, prop.pos_z);
    glScalef(half * 2.12f, 0.16f, half * 2.12f);
    PrimitiveMesh::drawCube(1.0f);
    glPopMatrix();

    // subtle ceiling collar around the top
    glColor3f(0.45f, 0.42f, 0.34f);
    glPushMatrix();
    glTranslatef(prop.pos_x, top_y - 0.06f, prop.pos_z);
    glScalef(half * 2.14f, 0.12f, half * 2.14f);
    PrimitiveMesh::drawCube(1.0f);
    glPopMatrix();
    glEnable(GL_TEXTURE_2D);
}

// void PropManager::drawGaragePillar(const WorldProp &prop) const
// └── draws a sturdy concrete parking column with a yellow safety band and plinth
void PropManager::drawGaragePillar(const WorldProp &prop) const {
    float half = prop.radius;
    float bottom_y = prop.pos_y;
    float height = prop.height;

    glDisable(GL_TEXTURE_2D);

    // concrete column shaft
    glColor3f(0.46f, 0.48f, 0.50f);
    glPushMatrix();
    glTranslatef(prop.pos_x, bottom_y + height * 0.5f, prop.pos_z);
    glScalef(half * 2.0f, height, half * 2.0f);
    PrimitiveMesh::drawCube(1.0f);
    glPopMatrix();

    // heavy lower concrete base plinth
    glColor3f(0.32f, 0.33f, 0.35f);
    glPushMatrix();
    glTranslatef(prop.pos_x, bottom_y + 0.22f, prop.pos_z);
    glScalef(half * 2.25f, 0.44f, half * 2.25f);
    PrimitiveMesh::drawCube(1.0f);
    glPopMatrix();

    // high-visibility yellow safety band around bumper/eye level
    glColor3f(0.86f, 0.68f, 0.14f);
    glPushMatrix();
    glTranslatef(prop.pos_x, bottom_y + 1.05f, prop.pos_z);
    glScalef(half * 2.08f, 0.38f, half * 2.08f);
    PrimitiveMesh::drawCube(1.0f);
    glPopMatrix();

    // black stripe splitting the yellow safety band
    glColor3f(0.14f, 0.14f, 0.14f);
    glPushMatrix();
    glTranslatef(prop.pos_x, bottom_y + 1.05f, prop.pos_z);
    glScalef(half * 2.11f, 0.10f, half * 2.11f);
    PrimitiveMesh::drawCube(1.0f);
    glPopMatrix();

    glEnable(GL_TEXTURE_2D);
}
