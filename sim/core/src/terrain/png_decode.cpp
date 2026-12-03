// PNG heightmap decoding through the vendored stb_image (extern/stb).
#include <cstring>

#include "societas/terrain/terrain.h"

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_ASSERT(x) ((void)0)
#include "stb/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace societas {

bool decode_heightmap_png(const uint8_t *data, size_t size, Heightmap &out, std::string &error) {
    if (data == nullptr || size < 8) {
        error = "empty or truncated heightmap";
        return false;
    }
    int w = 0, h = 0, channels = 0;
    stbi_us *pixels = stbi_load_16_from_memory(data, static_cast<int>(size), &w, &h, &channels, 1);
    if (pixels == nullptr) {
        const char *reason = stbi_failure_reason();
        error = std::string("could not decode heightmap PNG: ") + (reason ? reason : "unknown error");
        return false;
    }
    if (w < 2 || h < 2 || w > 16384 || h > 16384) {
        stbi_image_free(pixels);
        error = "heightmap size out of range";
        return false;
    }
    out.width = w;
    out.height = h;
    out.samples.assign(pixels, pixels + static_cast<size_t>(w) * h);
    stbi_image_free(pixels);
    return true;
}

}  // namespace societas
