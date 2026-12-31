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
uniform highp sampler2D sceneColor;
uniform float directExposure;
#endif
layout(location=0) out vec4 pixel;
#ifdef LSG_DISPLAY
layout(input_attachment_index=0,set=0,binding=0) uniform subpassInput sceneColor;
#endif

// Exposure, channel-wise Reinhard compression and a gamma-2 display approximation.
vec3 displayColor(vec3 radiance, float exposure) {
    vec3 x = clamp(radiance,0.0,65504.0)*exposure;
    return sqrt(x/(1.0+x));
}

// Smooth value noise. Hash four lattice corners in parallel. Keep inputs in
// world directions so the sky has no longitude seam and never scrolls on pan.
float cloud(vec2 p) {
    vec2 cell = floor(p);
    vec2 t = fract(p);
    t = t*t*(3.0-2.0*t);
    vec4 a = vec4(cell.xy, cell.xy+1.0);
    vec4 h = fract(a.xzxz*0.1031 + a.yyww*0.13787);
    h *= h+31.32;
    h = fract(h*(h+7.11));
    return mix(mix(h.x,h.y,t.x),mix(h.z,h.w,t.x),t.y);
}

vec3 skyLight(vec3 d) {
    vec2 p = vec2(d.x+0.37*d.z,d.y-0.21*d.z);
    float wide = cloud(4.3*p+2.8);
    float disk = exp2(-16.0*d.y*d.y);
    vec3 base = vec3(0.013,0.018,0.039) + vec3(0.014,0.020,0.043)*wide;
    if (disk < 0.001) return base;
    vec2 q = vec2(d.x-0.63*d.z,d.y+0.15*d.z);
    float wisps = cloud(q*12.0 + wide);
    float folds = cloud(p*27.0 + wisps*1.6);
    float fine = cloud(q*64.0 + folds) + 0.5*cloud(p*161.0);
    float density = 0.34*wide + 0.31*wisps + 0.23*folds + 0.12*fine;
    float y = d.y + (density-0.53)*0.21;
    float lane = y + (folds-0.5)*0.056 + (fine-0.75)*0.023;
    float dust = exp2(-720.0*lane*lane)*smoothstep(0.28,0.68,density);
    float core = exp2(-10.0*(1.0-dot(d,vec3(0.43,0.0,-0.90283))));
    float spine = exp2(-125.0*y*y);
    vec3 light = mix(vec3(0.11,0.18,0.31),vec3(0.52,0.34,0.23),core);
    vec3 gas = mix(vec3(0.10,0.22,0.38),vec3(0.43,0.11,0.24),smoothstep(0.33,0.74,wide));
    vec3 halo = disk*(0.11+0.44*density)*light;
    vec3 clouds = gas*disk*smoothstep(0.49,0.84,density)*0.49;
    return base + (halo + clouds + light*spine*density*density*1.7)*(1.0-0.86*dust);
}

// Projected stellar photosphere. Evaluate texture in object space so that
// spots and granules remain attached to the surface through an orbit.
vec3 photosphere(vec3 n, float facing) {
    vec2 p = n.xy + n.z*vec2(0.41,-0.65);
    vec2 q = n.yz + n.x*vec2(-0.53,0.57);
    float cells = cloud(p*13.0)*0.6 + cloud(q*24.0)*0.4;
    float granules = cloud(q*86.0+cells*3.0) + cloud(p*152.0)*0.5;
    float spots = smoothstep(0.72,0.88,cells+0.04*granules);
    float energy = (0.54+0.46*facing)*(0.38+0.60*cells+0.43*granules)*(1.0-0.91*spots);
    return mix(vec3(1.22,0.16,0.012),vec3(5.5,1.35,0.14),energy)*energy;
}

vec3 pointLight() {
    float r2 = dot(offset,offset);
    float core = exp2(-4.6*r2);
    float glow = 0.024*exp2(-0.92*r2) + 0.0025*exp2(-0.21*r2);
    return tint*(core + style.y*glow*(1.0-smoothstep(16.0,25.0,r2)));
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
        if (style.x == 1.0) {
            vec3 n = closest/d;
            n += 2.0*cross(rotation.xyz,cross(rotation.xyz,n)+rotation.w*n);
            vec2 p = n.xy+n.z*vec2(0.38,0.83);
            float rays = cloud(p*17.0) + 0.5*cloud(p*51.0);
            glow *= (1.0+1.5*rays);
        }
        float ring = body.w * (1.0-smoothstep(0.015,0.045,abs(d-1.35)));
        return vec4(2.0*hue*hue*glow*glow + vec3(0.42,1.8,4.0)*ring*distanceScale,0.0);
    }
    float facing = sqrt(max(0.0,1.0-d*d));
    vec3 n = closest-ray*facing;
    vec3 local = n+2.0*cross(rotation.xyz,cross(rotation.xyz,n)+rotation.w*n);
    if (style.x == 1.0) return vec4(photosphere(local,facing),1.0);
    // A graticule gives the eye a fixed reference during orbit and surface travel.
    vec2 uv = vec2(atan(local.z,local.x),asin(clamp(local.y,-1.0,1.0)))*3.81972;
    vec2 lines = smoothstep(vec2(0.46),vec2(0.5),abs(fract(uv+0.5)-0.5));
    float grid = max(lines.x,lines.y) * smoothstep(0.1,0.45,facing);
    float rim = pow(1.0-facing,3.0);
    float key = max(0.0,dot(local,vec3(-0.57,0.72,0.39)));
    vec3 color = hue*(0.19+0.68*key+0.9*rim+0.24*grid)+vec3(0.04,0.05,0.09)+0.28*rim;
    return vec4(color*color*1.7,1.0);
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
#ifdef LSG_DISPLAY
    if (style.x == 8.0) pixel = vec4(displayColor(subpassLoad(sceneColor).rgb,style.y),1.0);
    else pixel = control();
#else
#ifndef LSG_VULKAN
    if (style.x == 8.0) {
        vec3 hdr = texelFetch(sceneColor,ivec2(gl_FragCoord.xy),0).rgb;
        pixel = vec4(displayColor(hdr,style.y),1.0);
        return;
    }
    if (style.x >= 3.0) { pixel = control(); return; }
#endif
    if (style.x < 0.0) {
        vec3 sky = skyLight(normalize(tint));
        pixel = vec4(sky*sky,1.0);
    }
    else if (style.x == 0.0) pixel = vec4(pointLight(), 0.0);
    else pixel = beacon();
#ifndef LSG_VULKAN
    if (directExposure > 0.0) pixel.rgb = displayColor(pixel.rgb,directExposure);
#endif
#endif
}
