//
// Modified by Claude Opus 5.6 on 2026-12-22.
//
#version 450
#include <common.glsl>

// define descriptors
#define DESC_SMOOTH_ZOOM 1
#define DESC_ITERATION 2

// include descriptors
#include <desc_smooth_zoom.glsl>
#include <desc_iteration.glsl>

// include utilities
#include <utils_iteration.glsl>


layout(set = 0, binding = 0) uniform sampler2D canvas;
layout(set = 0, binding = 1) uniform sampler2DArray snapshot;


layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec2 fragTexcoord;

layout(location = 0) out vec4 color;

void main() {

    vec2 coord = gl_FragCoord.xy / iteration_info_settings.extent;

    float zoom_delta = pow(10, float(smooth_zoom_settings.log_zoom_delta));

    coord = (coord - 0.5f) / zoom_delta - smooth_zoom_settings.pos_delta + 0.5f;

    if (smooth_zoom_settings.inflection_count > 0) {
        vec2 aspect = vec2(float(iteration_info_settings.extent.x), float(iteration_info_settings.extent.y));
        float diag = length(aspect * 0.5f);
        for (int i = 0; i < smooth_zoom_settings.inflection_count; ++i) {
            vec4 pair = smooth_zoom_settings.inflection_points[i >> 1];
            vec2 rawP = ((i & 1) == 0) ? pair.xy : pair.zw;
            vec2 p0 = vec2(rawP.x, 1.0f - rawP.y);
            vec2 z = (coord - p0) * aspect / diag;
            z = vec2(z.x * z.x - z.y * z.y, 2.0f * z.x * z.y);
            coord = p0 + (z * diag) / aspect;
        }
    }

    // the previous image is shown until the pixel is computed
    if (smooth_zoom_settings.inflection_count > 0 || is_computed(get_log_iteration(ivec2(floor(coord * iteration_info_settings.extent))))) {
        color = texture(canvas, coord);
    } else {
        int bestLayer = -1;
        float bestScore = 1e9;
        vec2 bestUv = coord;
        for (int i = 0; i < 32; ++i) {
            vec4 p = smooth_zoom_settings.pyramid[i];
            if (p.w < 0.5f) continue;
            float scale = exp2(p.z * 3.321928094887362f);
            vec2 lUv = (coord - 0.5f - p.xy) * scale + 0.5f;
            if (lUv.x >= 0.001f && lUv.x <= 0.999f && lUv.y >= 0.001f && lUv.y <= 0.999f) {
                float score = (p.z >= -0.05f) ? abs(p.z) : (100.0f + abs(p.z));
                if (score < bestScore) {
                    bestScore = score;
                    bestLayer = i;
                    bestUv = lUv;
                }
            }
        }
        if (bestLayer >= 0) {
            color = texture(snapshot, vec3(bestUv, float(bestLayer)));
        } else {
            color = texture(snapshot, vec3(coord, 0.0f));
        }
    }
}
