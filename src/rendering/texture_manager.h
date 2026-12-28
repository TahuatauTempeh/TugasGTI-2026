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
    void uploadEntitySprite(TextureId texture_id, bool is_phantom);
    unsigned int hashPixel(int x, int y, int seed) const;

public:
    // constructor and destructor
    TextureManager();
    ~TextureManager();

    // prevent shallow copying of owned opengl texture handles
    TextureManager(const TextureManager &) = delete;
    TextureManager &operator=(const TextureManager &) = delete;

    // loading and lookup methods
    void loadAll();
    void loadThemeTextures(const MapTheme &theme);
    GLuint getTexture(TextureId texture_id) const;
};
