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

// Object-space materials stay fixed through camera motion and patch changes.
vec3 planetLight() {
    vec3 n = normalize(tint);
    vec3 sun = body.xyz;
    vec3 view = normalize(rotation.xyz-tint);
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
    vec3 normal = normalize(mix(n,face,0.64*smoothstep(0.0,0.006,h)));
    float day = max(0.0,dot(normal,sun));
    float light = smoothstep(-0.11,0.15,dot(n,sun));
    vec3 surface = base*(vec3(0.025,0.042,0.085)+light*(0.19+day*2.25));
    if (rotation.w>0.5) {
        float mu = max(dot(n,view),0.0);
        float path = 1.0/sqrt(mu*mu+0.007);
        float haze = 1.0-exp(-0.061*path);
        vec3 scatter = airLight(dot(n,sun),dot(-view,sun));
        surface = surface*(1.0-haze)+scatter*(haze+0.39*pow(1.0-mu,6.0));
    }
    return surface;
}
