//
// Created by Claude Opus 5.6 on 2026-12-27.
//
#ifndef DESC_RENDER_META_ESCAPE_POINT_INCLUDE
#define DESC_RENDER_META_ESCAPE_POINT_INCLUDE

// The length is 0 if it is not required. See utils_escape_point.glsl
layout (std430, set = DESC_RENDER_META, binding = 6) buffer EscapePoints {
    uvec2 values[];
} escape_points;

#endif
