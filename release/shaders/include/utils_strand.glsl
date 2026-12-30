//
// Created by Claude Opus 5.6 on 2026-12-27.
//
#include <common.glsl>
#include <desc_iteration.glsl>
#include <desc_fractal_surface.glsl>
#include <utils_complex.glsl>
#include <utils_escape_point.glsl>
#include <utils_iteration.glsl>

#ifndef UTILS_STRAND_INCLUDE
#define UTILS_STRAND_INCLUDE

// The smooth relief along the angle of z after escaping.
// The orbit is continued from the escape point, and the height is the sum of W(x_m) * cos(count * arg(z_m)).
// x_m is (the index of z_m) - (smooth iteration), so the height has no seams between the iterations.

const int STRAND_STEPS = 8;
// how many iterations are visible at the same time
const float STRAND_VISIBLE_STEPS = 4;

struct StrandOrbit {
    // ln|z_m| and z_m / |z_m|, because z_m can be greater than the maximum of float
    float log_radius[STRAND_STEPS + 1];
    vec2 direction[STRAND_STEPS + 1];
    // (the index of z_0) - (smooth iteration)
    float x;
    // the remainder of ESCAPE_POINT_ITERATION_PERIOD
    uint iteration;
};

bool is_strand_available() {
    return iteration_info_settings.escape_bailout > 0;
}

// false if the pixel has no escape point
bool strand_get_orbit(uint index, out StrandOrbit orbit) {
    uvec2 point = escape_point_settings.values[index];
    if (!is_escape_point_available(point)) return false;

    uvec2 extent = iteration_info_settings.extent;
    vec2 pixel = vec2(index % extent.x, index / extent.x) - vec2(extent) / 2;
    vec2 c = iteration_info_settings.escape_center + complex_mul(iteration_info_settings.escape_scale, pixel);
    vec2 z = decode_escape_point(point);

    orbit.log_radius[0] = log(length(z));
    orbit.direction[0] = normalize(z);
    for (int m = 0; m < STRAND_STEPS; ++m) {
        // z^2 + c, divided by |z|^2
        vec2 direction = orbit.direction[m];
        vec2 next = complex_mul(direction, direction) + c * exp(-2 * orbit.log_radius[m]);
        float radius = length(next);
        orbit.direction[m + 1] = next / radius;
        orbit.log_radius[m + 1] = 2 * orbit.log_radius[m] + log(radius);
    }

    orbit.x = log2(orbit.log_radius[STRAND_STEPS]) - STRAND_STEPS;
    orbit.iteration = decode_escape_iteration(point);
    return true;
}

// W(x), the height of z_m. It must be zero for z_(-1), because z before escaping is not stored.
float strand_get_weight(float x, out float derivative) {
    float bailout = iteration_info_settings.escape_bailout;
    float y = x - log2(log(bailout * bailout + bailout));
    derivative = 0;
    if (y <= 0 || y >= STRAND_VISIBLE_STEPS) return 0;

    float begin = min(y, 1.0);
    float end = max(y - (STRAND_VISIBLE_STEPS - 1), 0.0);
    float log_detail = log(max(surface_settings.strand_detail, 1e-3));

    float appeared = begin * begin * (3 - 2 * begin);
    float remained = 1 - end * end * (3 - 2 * end);
    float detail = exp(y * log_detail);
    derivative = detail * (6 * begin * (1 - begin) * remained + appeared * (log_detail * remained - 6 * end * (1 - end)));
    return appeared * remained * detail;
}

// (smooth iteration of the adjacent pixel) - (smooth iteration of the center)
bool strand_get_difference(ivec2 iter_coord, ivec2 offset, StrandOrbit center, out float difference) {
    StrandOrbit adjacent;
    if (!strand_get_orbit(get_iteration_index(iter_coord, offset), adjacent)) return false;

    difference = float(int(adjacent.iteration) - int(center.iteration)) - (adjacent.x - center.x);
    difference -= ESCAPE_POINT_ITERATION_PERIOD * round(difference / ESCAPE_POINT_ITERATION_PERIOD);
    return true;
}

// The gradient of the smooth iteration.
// fade : 0 if the iterations are too dense to display the strands, or the adjacent pixels are not available
vec2 strand_get_rate(ivec2 iter_coord, StrandOrbit center, out float fade) {
    const ivec2 OFFSETS[2] = ivec2[2](ivec2(1, 0), ivec2(0, 1));
    uint index = get_iteration_index(iter_coord);
    vec2 rate = vec2(0);
    float max_difference = 0;
    fade = 0;

    for (int i = 0; i < 2; ++i) {
        float next = 0;
        float previous = 0;
        if (!strand_get_difference(iter_coord, OFFSETS[i], center, next)) return vec2(0);
        if (!strand_get_difference(iter_coord, -OFFSETS[i], center, previous)) return vec2(0);

        // the adjacent pixel out of the image is the center itself
        if (get_iteration_index(iter_coord, OFFSETS[i]) == index) next = -previous;
        if (get_iteration_index(iter_coord, -OFFSETS[i]) == index) previous = -next;

        rate[i] = (next - previous) / 2;
        max_difference = max(max_difference, max(abs(next), abs(previous)));
    }

    fade = 1 - smoothstep(0.12, 0.45, max_difference);
    return rate;
}

// The height of the strands, multiplied by the fade. It bends the palette and the stripe.
// 0 if the strands are not available
float strand_get_height(ivec2 iter_coord) {
    if (!is_strand_available()) return 0;

    StrandOrbit orbit;
    if (!strand_get_orbit(get_iteration_index(iter_coord), orbit)) return 0;

    float fade;
    strand_get_rate(iter_coord, orbit, fade);
    if (fade <= 0) return 0;

    float count = float(surface_settings.strand_count);
    float height = 0;

    for (int m = 0; m <= STRAND_STEPS; ++m) {
        vec2 direction = orbit.direction[m];
        float derivative;
        height += strand_get_weight(orbit.x + m, derivative) * cos(count * atan(direction.y, direction.x));
    }
    return fade * height;
}

// The gradient of the height divided by the length of the gradient of the smooth iteration.
// The steepness does not depend on the distance between the iterations.
vec2 strand_get_tilt(ivec2 iter_coord) {
    if (surface_settings.strand_relief <= 0 || !is_strand_available()) return vec2(0);

    StrandOrbit orbit;
    if (!strand_get_orbit(get_iteration_index(iter_coord), orbit)) return vec2(0);

    float fade;
    vec2 rate = strand_get_rate(iter_coord, orbit, fade);
    if (fade <= 0 || rate == vec2(0)) return vec2(0);
    vec2 unit = normalize(rate);

    // The derivative of ln(z_m) by the pixel, it is a complex number because z_m is a polynomial of c.
    // The real part is the change of ln|z_m|, and the imaginary part is the change of the angle.
    vec2 w = -float(LN2) * orbit.log_radius[STRAND_STEPS] * vec2(unit.x, -unit.y);
    float count = float(surface_settings.strand_count);
    vec2 tilt = vec2(0);

    for (int m = STRAND_STEPS; m >= 0; --m) {
        vec2 direction = orbit.direction[m];
        if (m < STRAND_STEPS) {
            // z_(m+1)' = 2 * z_m * z_m' + 1, but 1 is much smaller than the others after escaping
            vec2 inverse_squared = complex_mul(direction, direction) * vec2(1, -1);
            w = complex_mul(complex_mul(w, orbit.direction[m + 1]), inverse_squared);
            w *= exp(orbit.log_radius[m + 1] - 2 * orbit.log_radius[m]) / 2;
        }

        float derivative;
        float weight = strand_get_weight(orbit.x + m, derivative);
        float angle = count * atan(direction.y, direction.x);
        tilt -= derivative * cos(angle) * unit;
        tilt -= weight * count * sin(angle) * vec2(w.y, w.x);
    }
    return fade * tilt;
}

#endif
