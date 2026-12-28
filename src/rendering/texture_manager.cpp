#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "rendering/texture_manager.h"

// constructor and destructor

// TextureManager::TextureManager()
// └── zeroes all texture handles until loadAll is called
TextureManager::TextureManager() : texture_ids{} {
}

// TextureManager::~TextureManager()
// └── releases allocated opengl textures when shutting down
TextureManager::~TextureManager() {
    glDeleteTextures(static_cast<int>(TextureId::count), texture_ids);
}

// loading and lookup methods

// void TextureManager::loadAll()
// └── loads the shared enemy sprite from disk
void TextureManager::loadAll() {
    loadTexture(TextureId::enemy, "Enemy_sprite.jpeg");
}

// void TextureManager::loadThemeTextures(const MapTheme &theme)
// └── generates seamless wall, floor, and ceiling textures matching the active map theme
void TextureManager::loadThemeTextures(const MapTheme &theme) {
    uploadProceduralTexture(TextureId::wall, theme.wall_texture_style);
    uploadProceduralTexture(TextureId::floor, theme.floor_texture_style);
    uploadProceduralTexture(TextureId::ceiling, theme.ceiling_texture_style);
}

// GLuint TextureManager::getTexture(TextureId texture_id) const
// └── returns the opengl texture handle for the requested texture slot
GLuint TextureManager::getTexture(TextureId texture_id) const {
    int index = static_cast<int>(texture_id);
    if (index < 0 || index >= static_cast<int>(TextureId::count)) {
        return 0;
    }
    return texture_ids[index];
}

// private helpers

// bool TextureManager::loadTexture(TextureId texture_id, const char *file_path)
// └── loads an image via stb_image and uploads mipmapped rgba texture data
bool TextureManager::loadTexture(TextureId texture_id, const char *file_path) {
    int image_width = 0;
    int image_height = 0;
    int channel_count = 0;

    stbi_set_flip_vertically_on_load(1);
    unsigned char *pixel_data = stbi_load(file_path, &image_width, &image_height, &channel_count, 4);
    if (!pixel_data) {
        std::fprintf(stderr, "failed to load texture: %s\n", file_path);
        return false;
    }

    int slot_index = static_cast<int>(texture_id);
    if (texture_ids[slot_index] == 0) {
        glGenTextures(1, &texture_ids[slot_index]);
    }
    glBindTexture(GL_TEXTURE_2D, texture_ids[slot_index]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    gluBuild2DMipmaps(GL_TEXTURE_2D, 4, image_width, image_height, GL_RGBA, GL_UNSIGNED_BYTE, pixel_data);
    stbi_image_free(pixel_data);
    return true;
}

// unsigned int TextureManager::hashPixel(int x, int y, int seed) const
// └── returns a deterministic pseudo-random byte value for crisp fabric and tile grain
unsigned int TextureManager::hashPixel(int x, int y, int seed) const {
    unsigned int value = static_cast<unsigned int>(x * 374761393 + y * 668265263 + seed * 1442695041);
    value = (value ^ (value >> 13)) * 1274126177u;
    return value ^ (value >> 16);
}

// void TextureManager::uploadProceduralTexture(TextureId texture_id, ProceduralTextureStyle style)
// └── synthesizes a seamless 256x256 rgba texture and uploads mipmaps to opengl
void TextureManager::uploadProceduralTexture(TextureId texture_id, ProceduralTextureStyle style) {
    const int size = 256;
    std::vector<unsigned char> pixels(static_cast<size_t>(size * size * 4));

    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float r = 180.0f;
            float g = 180.0f;
            float b = 180.0f;
            float grain = (static_cast<float>(hashPixel(x, y, 7) & 255) / 255.0f - 0.5f);

            if (style == ProceduralTextureStyle::yellow_wallpaper) {
                // muted backrooms yellow wallpaper with subtle vertical stripes and baseboard stain
                float stripe = std::sin(static_cast<float>(x) * (2.0f * pi_value / 16.0f)) * 7.0f;
                float diamond = ((x % 32 == 16 && y % 32 == 16) || (x % 32 == 0 && y % 32 == 0)) ? -14.0f : 0.0f;
                float stain = (y < 28) ? static_cast<float>(28 - y) * 1.4f : 0.0f;
                r = 212.0f + stripe + diamond + grain * 16.0f - stain * 1.3f;
                g = 194.0f + stripe * 0.9f + diamond + grain * 15.0f - stain * 1.3f;
                b = 112.0f + stripe * 0.4f + diamond * 0.5f + grain * 10.0f - stain * 0.9f;
                // dark brown wooden baseboard strip at the very bottom
                if (y < 14) {
                    r = 82.0f + grain * 12.0f;
                    g = 66.0f + grain * 10.0f;
                    b = 42.0f + grain * 8.0f;
                }
            } else if (style == ProceduralTextureStyle::damp_carpet) {
                // woven brownish-ochre damp office carpet
                float weave = ((x + y) % 2 == 0 ? 4.0f : -4.0f);
                float patch = std::sin(static_cast<float>(x) * 0.098f) * std::cos(static_cast<float>(y) * 0.098f) * 8.0f;
                r = 148.0f + weave + patch + grain * 22.0f;
                g = 128.0f + weave + patch * 0.9f + grain * 20.0f;
                b = 76.0f + weave * 0.5f + patch * 0.6f + grain * 14.0f;
            } else if (style == ProceduralTextureStyle::drop_ceiling) {
                // acoustic office ceiling grid with dark metal seams and tiny speckles
                int tile_x = x % 64;
                int tile_y = y % 64;
                bool is_seam = (tile_x < 2 || tile_x >= 62 || tile_y < 2 || tile_y >= 62);
                if (is_seam) {
                    r = 112.0f;
                    g = 108.0f;
                    b = 94.0f;
                } else {
                    float speckle = ((hashPixel(x, y, 23) & 31) == 0) ? -22.0f : 0.0f;
                    r = 216.0f + grain * 14.0f + speckle;
                    g = 210.0f + grain * 14.0f + speckle;
                    b = 186.0f + grain * 12.0f + speckle;
                }
            } else if (style == ProceduralTextureStyle::pool_tile) {
                int tile_x = x % 32;
                int tile_y = y % 32;
                bool is_grout = (tile_x < 2 || tile_y < 2);
                r = is_grout ? 160.0f : (225.0f + grain * 8.0f);
                g = is_grout ? 185.0f : (240.0f + grain * 8.0f);
                b = is_grout ? 195.0f : (245.0f + grain * 8.0f);
            } else {
                // fallback concrete texture
                r = 140.0f + grain * 24.0f;
                g = 140.0f + grain * 24.0f;
                b = 138.0f + grain * 22.0f;
            }

            size_t offset = static_cast<size_t>((y * size + x) * 4);
            pixels[offset] = static_cast<unsigned char>(std::max(0.0f, std::min(255.0f, r)));
            pixels[offset + 1] = static_cast<unsigned char>(std::max(0.0f, std::min(255.0f, g)));
            pixels[offset + 2] = static_cast<unsigned char>(std::max(0.0f, std::min(255.0f, b)));
            pixels[offset + 3] = 255;
        }
    }

    int slot_index = static_cast<int>(texture_id);
    if (texture_ids[slot_index] == 0) {
        glGenTextures(1, &texture_ids[slot_index]);
    }
    glBindTexture(GL_TEXTURE_2D, texture_ids[slot_index]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    gluBuild2DMipmaps(GL_TEXTURE_2D, 4, size, size, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
}
