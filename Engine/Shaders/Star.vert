layout(location=0) in vec3 position;
layout(location=1) in vec3 color;
layout(location=2) in float diameter;
#ifdef LSG_VULKAN
layout(push_constant) uniform Camera { mat4 mvp; vec2 inverseExtent; };
#define VERTEX gl_VertexIndex
layout(location=0) out vec3 tint;
layout(location=1) out vec2 offset;
#else
uniform mat4 mvp;
uniform vec2 inverseExtent;
#define VERTEX gl_VertexID
out vec3 tint;
out vec2 offset;
#endif

void main() {
    // Four corners per instance avoid the optional Vulkan largePoints feature.
    offset = vec2(float(VERTEX & 1), float(VERTEX >> 1)) * 2.0 - 1.0;
    vec4 clip = mvp * vec4(position, 1.0);
    clip.xy += offset * diameter * inverseExtent * clip.w;
    gl_Position = clip;
    tint = color;
}
