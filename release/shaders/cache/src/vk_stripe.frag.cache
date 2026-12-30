//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#version 450
#include <common.glsl>

// define descriptors
#define DESC_ITERATION 1
#define DESC_STRIPE 2
#define DESC_TIME 3
#define DESC_FRACTAL_SURFACE 4

// include descriptors
#include <desc_iteration.glsl>
#include <desc_stripe.glsl>
#include <desc_time.glsl>

// include utilities
#include <utils_iteration.glsl>
#include <utils_stripe.glsl>
#include <utils_strand.glsl>

layout (set = 0, binding = 0) uniform sampler2D canvas;

layout (location = 0) in vec3 fragColor;
layout (location = 1) in vec2 fragTexcoord;

layout (location = 0) out vec4 color;


void main() {

    ivec2 iter_coord = ivec2(gl_FragCoord.xy);
    double iteration = get_log_iteration(iter_coord);
    // the gradient and the height are expensive, so they are skipped if they are not used
    vec2 gradient = stripe_is_gradient_used() ? get_encoded_gradient(iter_coord) : vec2(GRADIENT_NOT_COMPUTED);
    float strand_height = stripe_settings.strand_bend != 0 ? strand_get_height(iter_coord) : 0;
    float multiplier = stripe_get_multiplier(
    iteration, get_modular_iteration(IMC_STRIPE1, iter_coord), get_modular_iteration(IMC_STRIPE2, iter_coord), gradient, 1, strand_height
    );

    color = vec4(texelFetch(canvas, ivec2(gl_FragCoord.xy), 0).rgb * multiplier, 1);
}
