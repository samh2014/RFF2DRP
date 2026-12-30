//
// Created by Claude Opus 5.6 on 2026-12-27.
//
#include <desc_render_meta_escape_point.glsl>
#include <utils_escape_point.glsl>

#ifndef UTILS_ESCAPE_POINT_RECORD_INCLUDE
#define UTILS_ESCAPE_POINT_RECORD_INCLUDE

// Used by the compute shaders to store the escape point of the pixel.

// false if the pixel already has the escape point
bool is_escape_point_required(uint index) {
    return escape_points.values.length() > 0 && !is_escape_point_available(escape_points.values[index]);
}

// iteration : iteration of the highest level
void record_escape_point(uint index, vec2 z, uint iteration) {
    if (dot(z, z) < ESCAPE_POINT_MAX_DISTANCE2) escape_points.values[index] = encode_escape_point(z, iteration);
}

// the pixel which is not escaped can exceed the bailout in the highest level
void clear_escape_point(uint index) {
    if (escape_points.values.length() > 0) escape_points.values[index] = uvec2(0);
}

#endif
