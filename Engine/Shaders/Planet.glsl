// Thin-atmosphere approximation. Rayleigh phase plus a narrow forward
// aerosol lobe, attenuated into twilight on the unlit side.
vec3 airLight(float solar, float cosine) {
    float phase = 0.75*(1.0+cosine*cosine);
    float forward = 0.014*pow(max(0.05,1.0-0.95*cosine),-1.5);
    vec3 blue = vec3(0.09,0.39,1.28)*phase;
    vec3 dusk = vec3(0.69,0.17,0.043);
    vec3 scatter = mix(dusk,blue,smoothstep(-0.12,0.22,solar))+vec3(1.0,0.73,0.46)*forward;
    return scatter*(0.045+0.95*smoothstep(-0.28,0.17,solar));
}

// Intersect a thin weather layer above the terrain along a viewing or sun ray.
vec3 layer(vec3 p, vec3 ray, float radius) {
    float mu = dot(p,ray);
    float t = sqrt(max(0.0,mu*mu+radius*radius-dot(p,p)))-mu;
    return (p+t*ray)/radius;
}

vec3 advect(vec3 n,float angle) {
    float s = sin(angle), c = cos(angle);
    return vec3(c*n.x+s*n.z,n.y,c*n.z-s*n.x);
}

float weather(vec3 p) {
    vec2 u = p.xy + p.z*vec2(0.71,-0.68);
    vec2 v = p.yz + p.x*vec2(0.48,0.39);
    float flow = cloud(4.5*u-0.7)+0.45*cloud(7.0*v);
    float front = cloud(10.0*v+flow*1.7);
    float detail = cloud(23.0*u+front*2.2)+0.56*cloud(49.0*v+flow*4.0);
    float cells = cloud(132.0*u+detail)+0.5*cloud(270.0*v);
    return smoothstep(0.555,0.82,0.35*front+0.21*flow+0.23*detail+0.104*cells);
}

vec3 waterLight(vec3 n, vec3 sun, vec3 view, float depth, float light) {
    float shelf = exp(-depth*680.0);
    vec3 blue = mix(vec3(0.006,0.037,0.14),vec3(0.017,0.31,0.38),shelf);
    // Flow in local tangent planes without a pole or longitude singularity.
    vec3 drift = advect(n,body.w*2.0);
    vec2 a = (drift.xy+0.63*drift.z)*380.0;
    vec2 b = (drift.yz-0.74*drift.x)*690.0;
    vec3 waves = vec3(cloud(a),cloud(b),cloud(a+b))-0.5;
    vec3 normal = normalize(n+waves*0.087);
    float mu = max(0.0,dot(normal,view));
    float fresnel = 0.021+0.979*pow(1.0-mu,5.0);
    float spec = max(0.0,dot(reflect(-sun,normal),view));
    float glint = (0.55*pow(spec,18.0)+12.0*pow(spec,170.0))*(0.16+fresnel);
    vec3 sky = vec3(0.19,0.4,0.73)*(0.5+0.5*mu);
    vec3 water = mix(blue*(0.32+1.9*max(0.0,dot(n,sun))),sky,fresnel);
    return blue*vec3(0.025,0.08,0.18)+light*(water+vec3(1.0,0.83,0.62)*glint);
}

// Object-space materials stay fixed through camera motion and patch changes.
vec3 planetLight() {
    vec3 n = normalize(tint);
    int material=int(sun.x);
    float seed=sun.y;
    vec3 sun = body.xyz;
    vec3 view = normalize(rotation.xyz-tint);
    int features = int(rotation.w);
    vec3 face = normalize(cross(dFdx(tint),dFdy(tint)));
    if (dot(face,n)<0.0) face = -face;
    vec2 p = n.xy + n.z*vec2(-0.62,0.43);
    vec2 q = n.yz + n.x*vec2(0.53,-0.78);
    float detail = cloud(p*54.0)+0.52*cloud(q*135.0)+0.24*cloud(p*370.0);
    float h = offset.x + (detail-0.87)*0.0016;
    float latitude = abs(n.y);
    float snow = smoothstep(0.78,0.92,latitude+0.07*detail+max(h,0.0)*18.0);
    float arid = smoothstep(0.36,0.78,cloud(q*6.0)+0.34*latitude);
    vec3 plants = mix(vec3(0.047,0.16,0.066),vec3(0.42,0.255,0.11),arid);
    vec3 land = mix(plants,vec3(0.23,0.19,0.155),smoothstep(0.004,0.012,h));
    land = mix(land,vec3(0.67,0.72,0.76),smoothstep(0.011,0.017,h));
    land *= 0.52+0.56*detail;
    vec3 base = mix(land,vec3(0.79,0.89,0.96),snow);
    // Material indices follow WorldType. Use direction-space fields to avoid
    // seams at cube edges, including in the latitude bands on giant planets.
    float lava=0.0;
    if (material==1) base=mix(vec3(0.32,0.09,0.025),vec3(0.92,0.56,0.24),0.64*detail);
    if (material==3) base=mix(vec3(0.14,0.38,0.58),vec3(0.92,0.98,1.0),0.7*detail);
    if (material==4) {
        float ridge=abs(cloud(p*8.0+seed+0.25*detail)-0.48);
        lava=1.0-smoothstep(0.012,0.064,ridge);
        base=vec3(0.14,0.092,0.087)*detail;
    }
    if (material==5 || material==6) {
        float swirl=cloud(q*4.0+seed*3.0)+0.32*cloud(p*16.0);
        float band=0.5+0.5*sin(n.y*48.0+swirl*4.3+seed*19.0);
        float stripe=0.56*band+0.44*cloud(vec2(p.x*2.0,n.y*49.0+swirl));
        base=material==5 ? mix(vec3(0.29,0.081,0.028),vec3(1.0,0.81,0.56),stripe) :
                            mix(vec3(0.018,0.14,0.44),vec3(0.17,0.79,0.96),stripe);
    }
    if (material==7) base=vec3(0.31,0.29,0.26)*detail;
    vec3 normal = normalize(mix(n,face,0.64*smoothstep(0.0,0.006,h)));
    float day = max(0.0,dot(normal,sun));
    float light = smoothstep(-0.11,0.15,dot(n,sun));
    vec3 surface = base*(vec3(0.025,0.042,0.085)+light*(0.19+day*2.25));
    surface+=vec3(2.4,0.21,0.012)*lava*lava;
    if (material==0 && h>0.0002 && h<0.005) {
        float channel=abs(cloud(q*9.0+0.16*cloud(p*31.0))-0.5);
        vec3 river=vec3(0.001,0.004,0.014)+vec3(0.01,0.13,0.21)*day;
        surface=mix(surface,river,(1.0-snow)*(1.0-smoothstep(0.0,0.012,channel)));
    }
    if ((features & 4)!=0 && h<0.0002) {
        float ocean = (1.0-smoothstep(-0.00018,0.0002,h))*(1.0-snow);
        surface = mix(surface,waterLight(n,sun,view,max(0.0,-h),light),ocean);
    }
    if ((features & 2)!=0) {
        vec3 low = advect(layer(tint,view,1.025),body.w);
        vec3 high = advect(layer(tint,view,1.036),2.0*body.w);
        float cover = weather(low);
        vec2 streak = high.xz*vec2(14.0,52.0)+high.y*vec2(19.0,-11.0);
        float cirrus = smoothstep(0.68,0.99,cloud(streak+cloud(streak*0.15)*3.0));
        float opacity = min(0.94,cover*0.92+0.36*cirrus);
        if (material==5 || material==6) opacity*=0.2;
        if (day>0.0) {
            vec3 shadowPoint = advect(layer(tint,sun,1.025),body.w);
            surface *= 1.0-0.52*weather(shadowPoint);
        }
        float sunward = dot(n,sun);
        vec3 silver = vec3(0.029,0.044,0.077)+smoothstep(-0.22,0.12,sunward)*
                      (0.36+2.65*max(0.0,sunward))*vec3(1.0,0.98,0.95);
        surface = mix(surface,silver,opacity);
    }
    if ((features & 1)!=0) {
        float mu = max(dot(n,view),0.0);
        float path = 1.0/sqrt(mu*mu+0.007);
        float haze = 1.0-exp(-0.061*path);
        vec3 scatter = airLight(dot(n,sun),dot(-view,sun));
        surface = surface*(1.0-haze)+scatter*(haze+0.39*pow(1.0-mu,6.0));
    }
    return surface;
}
