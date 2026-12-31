layout(location=0) in vec3 position;
layout(location=1) in vec3 color;
layout(location=2) in float diameter;
#ifdef LSG_VULKAN
layout(push_constant) uniform Camera { mat4 mvp; vec4 params; vec4 rect; vec4 sphere; vec4 spin; };
#define VERTEX gl_VertexIndex
layout(location=0) out vec3 tint;
layout(location=1) out vec2 offset;
layout(location=2) flat out vec2 style;
layout(location=3) flat out vec4 body;
layout(location=4) flat out vec4 rotation;
layout(location=5) flat out vec3 sun;
#else
uniform mat4 mvp;
uniform vec4 params, rect, sphere, spin;
#define VERTEX gl_VertexID
out vec3 tint;
out vec2 offset;
flat out vec2 style;
flat out vec4 body;
flat out vec4 rotation;
flat out vec3 sun;
#endif

void main() {
    // Four corners per instance avoid the optional Vulkan largePoints feature.
    offset = vec2(float(VERTEX & 1), float(VERTEX >> 1)) * 2.0 - 1.0;
    style = params.zw;
    body = sphere;
    rotation = spin;
    sun = mvp[3].xyz;
    if (style.x == 9.0) {
        // Convert object-space displacement to camera coordinates. Distances
        // are in sea-level radii, after double precision origin subtraction.
        vec3 v = position + 2.0*cross(spin.xyz,cross(spin.xyz,position)-spin.w*position) + sphere.xyz;
        // Clip planes are perpendicular to camera -Z. Radial distance
        // overestimates depth off axis and slices away the front hemisphere.
        float nearZ = max(0.002,-sphere.z-1.05);
        float farZ = nearZ+2.2;
        float depth = (-v.z-nearZ)*farZ/(farZ-nearZ);
        vec2 xy = v.xy*params.xy*2.0*style.y;
#ifdef LSG_VULKAN
        xy.y = -xy.y;
#else
        depth = 2.0*depth+v.z;
#endif
        gl_Position = vec4(xy,depth,-v.z);
        tint = position;
        offset = vec2(diameter,0.0); // signed elevation in the fourth float
        body = rect;
        rotation = vec4(-sphere.xyz-2.0*cross(spin.xyz,cross(spin.xyz,sphere.xyz)+spin.w*sphere.xyz),mvp[3].w);
    } else if (style.x == 0.0) {
        vec4 clip = mvp * vec4(position, 1.0);
        float peak = max(color.r,max(color.g,color.b));
        float halo = smoothstep(0.4,6.0,peak);
        float scale = clamp(1.0/(max(params.x,params.y)*800.0),0.80,1.65);
        float radius = 1.4+3.6*sqrt(halo);
        float width = max(1.65,diameter*scale);
        clip.xy += offset * radius * width * params.xy * clip.w;
        offset *= radius;
        style.y = halo;
        gl_Position = clip;
        tint = color;
    } else {
        vec2 point = rect.xy + offset * rect.zw;
        vec2 ndc = 2.0 * point * params.xy - 1.0;
        tint = vec3(ndc * vec2(0.5,-0.5) / params.xy, -style.y);
        if (style.x < 0.0) tint = mat3(mvp) * tint;
        if (style.x == 2.0) rotation = mvp[3];
#ifndef LSG_VULKAN
        ndc.y = -ndc.y;
#endif
        gl_Position = vec4(ndc, 0.0, 1.0);
    }
}
