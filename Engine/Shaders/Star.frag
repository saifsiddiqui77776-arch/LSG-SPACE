#ifdef LSG_VULKAN
layout(location=0) in vec3 tint;
layout(location=1) in vec2 offset;
#else
precision highp float;
in vec3 tint;
in vec2 offset;
#endif
layout(location=0) out vec4 pixel;

void main() {
    float coverage = 1.0 - smoothstep(0.3, 1.0, length(offset));
    pixel = vec4(tint * coverage, 0.0);
}
