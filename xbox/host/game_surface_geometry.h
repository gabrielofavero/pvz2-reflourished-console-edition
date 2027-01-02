/* Keep native display pixels separate from the physical render surface. SPDX-License-Identifier: GPL-2.0-only */
#ifndef PVZ2_GAME_SURFACE_GEOMETRY_H
#define PVZ2_GAME_SURFACE_GEOMETRY_H

#include <stdint.h>

struct game_surface_geometry {
    int32_t width, height;
    int32_t display_width, display_height;
};

static inline game_surface_geometry game_surface_dimensions(int32_t width, int32_t height)
{
    // The expansion supplies the 768-tier graphics. Small surfaces use the
    // corresponding virtual display while preserving their physical aspect ratio.
    const int32_t display_height = height > 0 && height < 720 ? 720 : height;
    const int32_t display_width = height > 0 ? (int32_t)((int64_t)width * display_height / height) : width;
    return {width, height, display_width, display_height};
}

static inline bool game_surface_scaled(const game_surface_geometry &surface)
{
    return surface.width != surface.display_width || surface.height != surface.display_height;
}

static inline int32_t game_surface_scale(int64_t value, int32_t source, int32_t destination)
{
    return source > 0 ? (int32_t)(value * destination / source) : (int32_t)value;
}

static inline int32_t game_surface_input_x(const game_surface_geometry &surface, int32_t value)
{
    return game_surface_scale(value, surface.width, surface.display_width);
}

static inline int32_t game_surface_input_y(const game_surface_geometry &surface, int32_t value)
{
    return game_surface_scale(value, surface.height, surface.display_height);
}

static inline void game_surface_drawable_rect(const game_surface_geometry &surface, int32_t rect[4])
{
    if (!game_surface_scaled(surface)) return;
    // Transform both edges so adjacent viewports and hit regions stay adjacent.
    const int32_t right = game_surface_scale((int64_t)rect[0] + rect[2], surface.display_width, surface.width);
    const int32_t bottom = game_surface_scale((int64_t)rect[1] + rect[3], surface.display_height, surface.height);
    rect[0] = game_surface_scale(rect[0], surface.display_width, surface.width);
    rect[1] = game_surface_scale(rect[1], surface.display_height, surface.height);
    rect[2] = right - rect[0];
    rect[3] = bottom - rect[1];
}

#endif
