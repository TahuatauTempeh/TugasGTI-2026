#pragma once

#include "core/game_config.h"
#include "world/map_theme.h"

// loads image textures and synthesizes seamless procedural textures per map theme
class TextureManager {
private:
    // opengl texture handles indexed by TextureId
    GLuint texture_ids[static_cast<int>(TextureId::count)];

    // private helpers
    bool loadTexture(TextureId texture_id, const char *file_path);
    void uploadProceduralTexture(TextureId texture_id, ProceduralTextureStyle style);
    void uploadEntitySprite(TextureId texture_id, bool is_phantom);
    unsigned int hashPixel(int x, int y, int seed) const;

public:
    // constructor and destructor
    TextureManager();
    ~TextureManager();

    // loading and lookup methods
    void loadAll();
    void loadThemeTextures(const MapTheme &theme);
    GLuint getTexture(TextureId texture_id) const;
};
