//
// Created by Claude Opus 5.6 on 2026-12-27.
//
#ifndef UTILS_ESCAPE_POINT_INCLUDE
#define UTILS_ESCAPE_POINT_INCLUDE

// Same as EscapePoint of the CPU.
// z of the highest level, when |z| exceeds the bailout for the first time. It is zero if it does not exist.

// the strands are not visible if it is farther than this
const float ESCAPE_POINT_MAX_DISTANCE2 = 1e36;

// the lower bits of each float are replaced to the iteration
const uint ESCAPE_POINT_ITERATION_BITS = 3;
const uint ESCAPE_POINT_ITERATION_MASK = (1 << ESCAPE_POINT_ITERATION_BITS) - 1;
// the iterations are the remainder of this
const float ESCAPE_POINT_ITERATION_PERIOD = 64;

bool is_escape_point_available(uvec2 point) {
    return point != uvec2(0);
}

uvec2 encode_escape_point(vec2 z, uint iteration) {
    uvec2 bits = uvec2(iteration, iteration >> ESCAPE_POINT_ITERATION_BITS) & ESCAPE_POINT_ITERATION_MASK;
    return (floatBitsToUint(z) & ~ESCAPE_POINT_ITERATION_MASK) | bits;
}

vec2 decode_escape_point(uvec2 point) {
    return uintBitsToFloat(point & ~ESCAPE_POINT_ITERATION_MASK);
}

uint decode_escape_iteration(uvec2 point) {
    uvec2 bits = point & ESCAPE_POINT_ITERATION_MASK;
    return bits.x | bits.y << ESCAPE_POINT_ITERATION_BITS;
}

#endif
