#ifdef LSG_VULKAN
layout(location=0) in vec3 tint;
layout(location=1) in vec2 offset;
layout(location=2) flat in vec2 style;
layout(location=3) flat in vec4 body;
layout(location=4) flat in vec4 rotation;
layout(location=5) flat in vec3 sun;
#else
precision highp float;
in vec3 tint;
in vec2 offset;
flat in vec2 style;
flat in vec4 body;
flat in vec4 rotation;
flat in vec3 sun;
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

// Distant galaxy in a tangent plane. The arm centreline uses the generator's
// logarithmic pitch and bar radius. Work is bounded to a small patch of sky.
vec3 island(vec3 d) {
    vec3 axis=normalize(vec3(-0.146,0.218,-1.0));
    if (dot(d,axis)<0.957) return vec3(0.0);
    vec3 east=normalize(vec3(-axis.z,0.0,axis.x));
    vec2 p=vec2(dot(d,east),dot(d,cross(east,axis)))*5.6;
    p=mat2(0.81,0.586,-0.586,0.81)*p;
    int shape=int(rotation.x);
    p.y*=shape==2 ? 1.25 : 1.73;
    float r=length(p);
    if (r>1.45) return vec3(0.0);
    float noise=cloud(6.0*p+rotation.w);
    float knot=cloud(p*22.0+noise*2.8);
    float grain=cloud(p*97.0+knot)+0.5*cloud(p*220.0);
    float mottling=0.36*noise+0.34*knot+0.2*grain;
    float falloff=1.0-smoothstep(0.42,1.32,r);
    vec3 blue=vec3(0.32,0.58,1.0), gold=vec3(1.0,0.75,0.53);
    vec3 core=gold*(1.6*exp(-r*13.0)+0.18*exp(-r*3.0));
    if (shape==2) return core*falloff*(1.4+0.1*grain);
    if (shape>=4) return mix(blue,gold,noise)*smoothstep(0.28,0.87,mottling)*falloff*(shape==4 ? 0.74 : 0.39);
    float inner=shape==1 ? 0.28 : 0.09;
    float theta=atan(p.y,p.x+0.00001)-rotation.w;
    float arm=theta-rotation.z*log(max(r,inner)/inner);
    float angle=rotation.y*arm+(mottling-0.5)*2.6;
    float ridge=shape==3 ? 0.23 : pow(0.5+0.5*cos(angle),3.0);
    float dust=shape==3 ? 0.0 : pow(0.5+0.5*cos(angle+0.56),9.0)*sun.z;
    if (shape==1) core+=gold*exp(-abs(sin(theta))*r*19.0)*(1.0-smoothstep(0.16,0.33,r))*0.63;
    vec3 light=mix(gold,blue,smoothstep(0.11,0.54,r));
    vec3 knots=vec3(1.0,0.28,0.5)*smoothstep(0.67,0.85,mottling);
    vec3 arms=(light*0.85+knots)*ridge*smoothstep(inner*0.7,inner*1.2,r);
    return (core+(light*0.18+arms)*mottling)*(1.0-0.71*dust)*falloff;
}

vec3 nebulaLight(vec3 d,vec3 sky) {
    vec3 v=(d-body.xyz)*body.w;
    float r=length(v);
    if (r>1.35) return sky;
    vec2 p=v.xy+vec2(-0.4,0.63)*v.z+rotation.w;
    float bulk=cloud(p*2.7);
    float warp=cloud(p*5.1+bulk*1.4);
    float lace=cloud(p*13.0+warp*2.2);
    float fine=cloud(p*35.0+lace*1.5)+0.45*cloud(p*95.0+warp);
    float gas=0.37*bulk+0.30*warp+0.21*lace+0.14*fine;
    float edge=1.0-smoothstep(0.27,1.35,r);
    float density=edge*smoothstep(0.24,0.81,gas)*(0.56+sun.y);
    float dust=smoothstep(0.49,0.77,warp*0.72+fine*0.28)*edge;
    vec3 hue=mix(vec3(0.24,0.33,0.83),vec3(0.97,0.22,0.42),smoothstep(0.25,0.68,bulk));
    if (sun.x==1.0) hue=mix(vec3(0.09,0.29,0.77),vec3(0.38,0.87,1.0),lace);
    if (sun.x==2.0) return sky*(1.0-0.93*clamp(density+dust,0.0,1.0));
    if (sun.x>=3.0) {
        float shell=abs(r-0.62+0.28*(gas-0.5));
        density*=0.32+2.3*exp(-shell*(sun.x==3.0 ? 13.0 : 32.0));
        hue=mix(vec3(0.08,0.89,0.81),vec3(1.0,0.23,0.12),smoothstep(0.47,0.71,r));
    }
    return (sky+hue*density*0.78)*(1.0-0.74*dust);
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
    return sun*sun*mix(1.1,5.0,energy)*energy;
}

vec3 pointLight() {
    float r2 = dot(offset,offset);
    float core = exp2(-4.6*r2);
    float glow = 0.024*exp2(-0.92*r2) + 0.0025*exp2(-0.21*r2);
    return tint*(core + style.y*glow*(1.0-smoothstep(16.0,25.0,r2)));
}

// PLANET_SHADER

// Fine regolith and overlapping bowls. Blend three planar projections so
// the crater pattern stays attached to the rotating moon across its poles.
float impacts(vec2 p) {
    vec2 cell=floor(p);
    float seed=cloud(cell);
    vec2 center=0.5+0.26*(vec2(seed,cloud(cell+19.0))-0.5);
    float d=length(fract(p)-center)/(0.09+0.23*seed);
    float rim=1.0-smoothstep(0.0,0.19,abs(d-1.0));
    return 0.34*rim-0.36*(1.0-smoothstep(0.61,1.0,d));
}

vec3 moon(vec3 n, vec3 local) {
    vec3 weight=local*local;
    float relief=dot(weight,vec3(impacts(local.yz*6.0),impacts(local.zx*6.0),impacts(local.xy*6.0)));
    vec2 p=local.xy+local.z*vec2(0.48,-0.74);
    float rock=0.44+0.54*cloud(p*4.1)+0.18*cloud(p*46.0)+0.14*cloud(p*170.0)+relief;
    float daylight=max(dot(n,sun),0.0);
    return rock*(vec3(0.024,0.029,0.046)+vec3(1.18,1.04,0.93)*sqrt(daylight));
}

// Ray intersection keeps the horizon correct
// when the camera is close enough for the center to leave the screen.
vec4 beacon() {
    vec3 ray = normalize(tint);
    float along = dot(body.xyz,ray);
    if (along <= 0.0) return vec4(0.0);
    vec3 closest = ray*along - body.xyz;
    float d = length(closest);
    vec3 hue = sun;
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
        float width = clamp(1.2*along/style.y,0.002,0.04);
        float ring = body.w * (1.0-smoothstep(0.45*width,1.4*width,abs(d-1.15)));
        vec3 halo = style.x==1.0 ? 2.0*hue*hue*glow*glow : vec3(0.0);
#ifndef LSG_DISPLAY
        if (style.x==2.0 && rotation.w>0.5 && d<1.065) {
            float density = exp(-70.0*(d-1.0))*(1.0-smoothstep(1.03,1.065,d));
            halo = airLight(dot(closest/d,rotation.xyz),dot(ray,rotation.xyz))*density;
        }
#endif
        return vec4(halo + vec3(0.42,1.8,4.0)*ring*distanceScale,0.0);
    }
    float facing = sqrt(max(0.0,1.0-d*d));
    vec3 n = closest-ray*facing;
    vec3 local = n+2.0*cross(rotation.xyz,cross(rotation.xyz,n)+rotation.w*n);
    if (style.x==10.0) return vec4(moon(n,local),1.0);
    return style.x==1.0 ? vec4(photosphere(local,facing),1.0) : vec4(0.0);
}

float ink(float distanceToLine) { return 1.0-smoothstep(0.032,0.061,distanceToLine); }

float glyph(vec2 p,int code) {
    vec2 a=abs(p);
    if (code==10) return ink(abs(a.x-a.y))*step(max(a.x,a.y),0.17);
    if (code==12) return ink(a.y)*step(a.x,0.16);
    // Seven segments, clockwise from the top with bit 6 in the middle.
    const int bits[12]=int[12](63,6,91,79,102,109,125,7,127,111,0,94);
    int mask=bits[code%16];
    float line=code>=16 ? ink(length(p-vec2(0.286,0.325))) : 0.0;
    int h=p.y < -0.17 ? 0 : (p.y>0.17 ? 3 : 6);
    int v=p.x>0.0 ? (p.y<0.0 ? 1 : 2) : (p.y<0.0 ? 5 : 4);
    if ((mask & (1<<h))!=0) line=max(line,ink(length(vec2(max(0.0,a.x-0.157),min(a.y,abs(a.y-0.34))))));
    if ((mask & (1<<v))!=0) line=max(line,ink(length(vec2(a.x-0.185,max(0.0,abs(a.y-0.17)-0.117)))));
    return line;
}

vec4 timeBar() {
    vec2 p=offset*vec2(5.8,1.0);
    float d=length(vec2(max(abs(p.x)-4.8,0.0),p.y));
    float alpha=(1.0-smoothstep(0.94,0.99,d))*0.88;
    vec3 accent=style.y<0.0 ? vec3(0.33,0.91,0.78) : vec3(0.44,0.76,1.0);
    vec3 base=mix(vec3(0.048,0.083,0.15),accent,0.55*ink(abs(d-0.93)));
    float icon=0.0;
    if (p.x < -3.6) {
        vec2 q=vec2(p.x+4.6,abs(p.y));
        if (style.y<0.0) icon=step(-0.21,q.x)*step(q.x+1.55*q.y,0.39);
        else icon=step(abs(abs(q.x)-0.145),0.081)*step(q.y,0.33);
    } else if (p.x < -1.6 || p.x > 3.6) {
        vec2 q=abs(p-vec2(p.x>0.0 ? 4.6 : -2.6,0.0));
        icon=ink(q.y)*step(q.x,0.31);
        if (p.x>0.0) icon=max(icon,ink(q.x)*step(q.y,0.31));
    } else {
        float x=(p.x-1.0)/0.65+0.5*abs(style.y);
        int i=int(floor(x));
        if (i>=0 && i<int(abs(style.y))) {
            float code=i<4 ? body[i] : rotation[i-4];
            icon=glyph(vec2((fract(x)-0.5)*0.65,p.y),int(code));
        }
        accent=vec3(0.9,0.95,1.0);
    }
    return vec4(mix(base,accent,icon)*alpha,alpha);
}

vec4 control() {
    if (style.x==11.0) return timeBar();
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
    } else if (style.x==12.0 || style.x==13.0) {
        if (style.x==12.0) {
            float angle=atan(offset.y,offset.x+0.0001)+5.4*r;
            icon=max(1.0-smoothstep(0.12,0.18,r),ink(abs(sin(angle))*r)*step(r,0.55));
        } else {
            vec2 q=mat2(0.88,0.475,-0.475,0.88)*offset;
            icon=max(ink(abs(r-0.33)),ink(abs(length(q*vec2(1.0,3.0))-0.572)*0.52));
        }
        if (style.y>0.0) {
            float a=style.y*0.785398;
            float dotSize=length(offset-0.755*vec2(sin(a),-cos(a)));
            icon=max(icon,1.0-smoothstep(0.067,0.11,dotSize));
            base=vec3(0.09,0.25,0.48);
        }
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
    if ((style.x >= 3.0 && style.x < 8.0) || style.x>=11.0) { pixel = control(); return; }
#endif
    if (style.x < 0.0) {
        vec3 d=normalize(tint);
        vec3 sky = skyLight(d);
        if (body.w>0.0) sky=nebulaLight(d,sky+island(d));
        pixel = vec4(sky*sky,1.0);
    }
    else if (style.x == 0.0) pixel = vec4(pointLight(), 0.0);
    else if (style.x == 9.0) pixel = vec4(planetLight(),1.0);
    else pixel = beacon();
#ifndef LSG_VULKAN
    if (directExposure > 0.0) pixel.rgb = displayColor(pixel.rgb,directExposure);
#endif
#endif
}
