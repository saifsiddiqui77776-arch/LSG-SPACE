#ifdef LSG_VULKAN
layout(location=0) in vec3 tint;
layout(location=1) in vec2 offset;
layout(location=2) flat in vec2 style;
layout(location=3) flat in vec4 body;
layout(location=4) flat in vec4 rotation;
#else
precision highp float;
in vec3 tint;
in vec2 offset;
flat in vec2 style;
flat in vec4 body;
flat in vec4 rotation;
#endif
layout(location=0) out vec4 pixel;

vec3 skyLight(vec3 direction) {
    float disk = exp2(-18.0*direction.y*direction.y);
    return vec3(0.018,0.023,0.049) + disk*vec3(0.052,0.078,0.135);
}

// Synthetic reference spheres. Ray intersection keeps the horizon correct
// when the camera is close enough for the center to leave the screen.
vec4 beacon() {
    vec3 ray = normalize(tint);
    float along = dot(body.xyz,ray);
    if (along <= 0.0) return vec4(0.0);
    vec3 closest = ray*along - body.xyz;
    float d = length(closest);
    vec3 hue = style.x == 1.0 ? vec3(1.0,0.54,0.19) : vec3(0.19,0.68,1.0);
    if (d > 1.0) {
        float distanceScale = smoothstep(1.0,3.0,length(body.xyz));
        float decay = mix(92.0,5.0,distanceScale);
        float glow = 0.45*exp(-decay*(d-1.0)) * (1.0-smoothstep(1.6,2.3,d));
        float ring = body.w * (1.0-smoothstep(0.015,0.045,abs(d-1.35)));
        return vec4(hue*glow + vec3(0.54,0.86,1.0)*ring*distanceScale,0.0);
    }
    float facing = sqrt(max(0.0,1.0-d*d));
    vec3 n = closest-ray*facing;
    vec3 local = n+2.0*cross(rotation.xyz,cross(rotation.xyz,n)+rotation.w*n);
    // A graticule gives the eye a fixed reference during orbit and surface travel.
    vec2 uv = vec2(atan(local.z,local.x),asin(clamp(local.y,-1.0,1.0)))*3.81972;
    vec2 lines = smoothstep(vec2(0.46),vec2(0.5),abs(fract(uv+0.5)-0.5));
    float grid = max(lines.x,lines.y) * smoothstep(0.1,0.45,facing);
    float rim = pow(1.0-facing,3.0);
    float key = max(0.0,dot(local,vec3(-0.57,0.72,0.39)));
    vec3 color = hue*(0.19+0.68*key+0.9*rim+0.24*grid)+vec3(0.04,0.05,0.09)+0.28*rim;
    return vec4(color,1.0);
}

float ink(float distanceToLine) { return 1.0-smoothstep(0.032,0.061,distanceToLine); }

vec4 control() {
    float r = length(offset);
    vec2 p = abs(offset);
    vec3 blue = vec3(0.32,0.70,1.0);
    vec3 fg = vec3(0.85,0.92,1.0);
    float alpha = (1.0-smoothstep(0.94,0.99,r))*0.76;
    vec3 base = vec3(0.055,0.092,0.16);
    float edge = 1.0-smoothstep(0.008,0.031,abs(r-0.924));
    float icon = 0.0;
    if (style.x == 3.0) {
        alpha *= 0.58;
        icon = 0.62*ink(abs(min(p.x,p.y))) * step(0.68,r)*step(r,0.82);
    } else if (style.x == 4.0) {
        base = vec3(0.15,0.43,0.78);
        icon = 0.55*(1.0-smoothstep(0.84,0.92,r));
    } else if (style.x == 5.0) {
        if (style.y > 0.0) base = style.y == 3.0 ? vec3(0.13,0.53,0.48) : vec3(0.12,0.37,0.79);
        icon = max(ink(abs(r-0.39)), ink(min(p.x,p.y))*step(0.26,r)*step(r,0.56));
        icon = max(icon,1.0-smoothstep(0.075,0.115,r));
    } else if (style.x == 6.0) {
        icon = ink(abs(r-0.41))*step(-2.3,atan(offset.y,offset.x));
        vec2 tip = offset-vec2(-0.38,-0.19);
        icon = max(icon,ink(min(abs(tip.x),abs(tip.y)))*step(0.0,min(tip.x,-tip.y))*step(length(tip),0.29));
    } else {
        for (int i=0; i<3; ++i) {
            float x = offset.x - float(i-1)*0.29;
            icon = max(icon,ink(abs(x+0.72*p.y-0.12))*step(p.y,0.33)*(float(i)<=style.y ? 1.0 : 0.28));
        }
    }
    return vec4(mix(mix(base,blue,edge*0.65),fg,icon)*alpha,alpha);
}

void main() {
    if (style.x < 0.0) pixel = vec4(skyLight(normalize(tint)),1.0);
    else if (style.x == 0.0) {
        float coverage = 1.0 - smoothstep(0.3, 1.0, length(offset));
        pixel = vec4(tint * coverage, 0.0);
    } else if (style.x < 3.0) pixel = beacon();
    else pixel = control();
}
