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
// └── loads the stalker image from assets/ and synthesizes lurker and phantom sprites
void TextureManager::loadAll() {
    loadTexture(TextureId::enemy_stalker, "assets/Enemy_sprite.jpeg");
    uploadEntitySprite(TextureId::enemy_lurker, false);
    uploadEntitySprite(TextureId::enemy_phantom, true);
}

// void TextureManager::loadThemeTextures(const MapTheme &theme)
// └── loads real wall, floor, and ceiling image files from assets/ for the active theme
void TextureManager::loadThemeTextures(const MapTheme &theme) {
    loadTexture(TextureId::wall, theme.wall_texture_path.c_str());
    loadTexture(TextureId::floor, theme.floor_texture_path.c_str());
    loadTexture(TextureId::ceiling, theme.ceiling_texture_path.c_str());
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
// └── returns a deterministic pseudo-random byte value for entity sprite noise
unsigned int TextureManager::hashPixel(int x, int y, int seed) const {
    // cast to unsigned before multiplying to avoid signed overflow under ubsan
    unsigned int value = static_cast<unsigned int>(x) * 374761393u
        + static_cast<unsigned int>(y) * 668265263u
        + static_cast<unsigned int>(seed) * 1442695041u;
    value = (value ^ (value >> 13)) * 1274126177u;
    return value ^ (value >> 16);
}

// void TextureManager::uploadEntitySprite(TextureId texture_id, bool is_phantom)
// └── synthesizes transparent 128x128 rgba sprites for the lurker and phantom entities
void TextureManager::uploadEntitySprite(TextureId texture_id, bool is_phantom) {
    const int size = 128;
    std::vector<unsigned char> pixels(static_cast<size_t>(size * size * 4), 0);

    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float nx = (static_cast<float>(x) / static_cast<float>(size - 1)) * 2.0f - 1.0f;
            float ny = static_cast<float>(y) / static_cast<float>(size - 1);
            float noise = (static_cast<float>(hashPixel(x, y, is_phantom ? 41 : 17) & 255) / 255.0f - 0.5f);

            unsigned char r = 0;
            unsigned char g = 0;
            unsigned char b = 0;
            unsigned char a = 0;

            if (is_phantom) {
                // tall tattered pale-grey apparition with hollow dark eyes
                float width_profile = 0.28f + 0.14f * std::sin(ny * pi_value);
                if (ny > 0.72f) {
                    float head_dx = nx / 0.24f;
                    float head_dy = (ny - 0.84f) / 0.14f;
                    if (head_dx * head_dx + head_dy * head_dy <= 1.0f) {
                        r = static_cast<unsigned char>(210 + noise * 22);
                        g = static_cast<unsigned char>(216 + noise * 22);
                        b = static_cast<unsigned char>(225 + noise * 20);
                        a = 210;
                        // hollow dark eye sockets
                        float left_eye = std::hypot(nx + 0.08f, (ny - 0.85f) * 1.4f);
                        float right_eye = std::hypot(nx - 0.08f, (ny - 0.85f) * 1.4f);
                        if (left_eye < 0.045f || right_eye < 0.045f) {
                            r = 12;
                            g = 12;
                            b = 18;
                            a = 250;
                        }
                    }
                } else if (std::fabs(nx) < width_profile) {
                    float wisp = std::sin(nx * 14.0f) * 0.08f;
                    float fade = std::max(0.0f, std::min(1.0f, (ny + wisp) * 1.5f));
                    r = static_cast<unsigned char>(195 + noise * 26);
                    g = static_cast<unsigned char>(202 + noise * 26);
                    b = static_cast<unsigned char>(214 + noise * 24);
                    a = static_cast<unsigned char>(fade * 190.0f);
                }
            } else {
                // hunched dark shadow lurker with glowing pale eyes
                float body_w = (ny < 0.65f) ? (0.44f - ny * 0.18f) : 0.0f;
                float head_dx = nx / 0.25f;
                float head_dy = (ny - 0.70f) / 0.16f;
                bool in_head = (head_dx * head_dx + head_dy * head_dy <= 1.0f);
                bool in_body = (ny >= 0.05f && ny < 0.68f && std::fabs(nx) < body_w + noise * 0.08f);

                if (in_head || in_body) {
                    r = static_cast<unsigned char>(std::max(8.0f, 22.0f + noise * 18.0f));
                    g = static_cast<unsigned char>(std::max(8.0f, 20.0f + noise * 16.0f));
                    b = static_cast<unsigned char>(std::max(10.0f, 26.0f + noise * 20.0f));
                    float edge = in_head ? 1.0f : std::max(0.0f, std::min(1.0f, (body_w - std::fabs(nx)) * 5.0f));
                    a = static_cast<unsigned char>(std::min(245.0f, 150.0f + edge * 95.0f));

                    // glowing pale-yellow pinpoint eyes
                    float left_eye = std::hypot(nx + 0.085f, (ny - 0.72f) * 1.5f);
                    float right_eye = std::hypot(nx - 0.085f, (ny - 0.72f) * 1.5f);
                    if (left_eye < 0.04f || right_eye < 0.04f) {
                        r = 255;
                        g = 242;
                        b = 175;
                        a = 255;
                    }
                }
            }

            size_t offset = static_cast<size_t>((y * size + x) * 4);
            pixels[offset] = r;
            pixels[offset + 1] = g;
            pixels[offset + 2] = b;
            pixels[offset + 3] = a;
        }
    }

    int slot_index = static_cast<int>(texture_id);
    if (texture_ids[slot_index] == 0) {
        glGenTextures(1, &texture_ids[slot_index]);
    }
    glBindTexture(GL_TEXTURE_2D, texture_ids[slot_index]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    gluBuild2DMipmaps(GL_TEXTURE_2D, 4, size, size, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
}
