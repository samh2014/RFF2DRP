#ifndef DESC_SMOOTH_ZOOM_INCLUDE
#define DESC_SMOOTH_ZOOM_INCLUDE

layout(set = DESC_SMOOTH_ZOOM, binding = 0) uniform SmoothZoomUBO{
    vec2 pos_delta;
    double log_zoom_delta;
    int inflection_count;
    int _pad0;
    int _pad1;
    int _pad2;
    vec4 inflection_points[6];
    vec4 pyramid[32];
} smooth_zoom_settings;

#endif