// World axes: +X screen right, +Y away from the viewer, +Z up. Units are metres.
cbuffer Frame : register(b0) {
    row_major float4x4 ViewProj, LightProj;
    float4 Eye;                       // xyz, time
    float4 KeyDir /* w: floor height */, KeyCol, SkyCol, GroundCol, RimDir;
    float4 Fur;                       // width scale, min pixel width, pixels per metre at the dog, points per strand
    float4 Misc;                      // shadow map size, floor shadow strength, wetness, wind
    float4 Feet[4];                   // xyz, height above the floor
    float4 Blobs[12];                 // props: xy, radius, strength
    float4 Tint;                      // coat colour change, and how much of it to use
};
struct Bone { float4 r0, r1, r2, lag; };
StructuredBuffer<Bone> Bones : register(t0);

float3 Xf(float4 a, float4 b, float4 c, float3 p) { float4 q = float4(p, 1); return float3(dot(a, q), dot(b, q), dot(c, q)); }
void Blend(uint bi, uint bw, out float4 a, out float4 b, out float4 c, out float4 lag) {   // lag.w is how wet the coat is
    a = b = c = 0; lag = 0;
    [unroll] for (uint i = 0; i < 4; ++i) {
        float w = ((bw >> (8 * i)) & 255) / 255.0;
        Bone k = Bones[(bi >> (8 * i)) & 255];
        a += w * k.r0; b += w * k.r1; c += w * k.r2; lag += w * k.lag;
    }
}
// Recolours the coloured parts of the coat and leaves white fur alone, unless Tint.w is 2 (an all-white breed).
float3 Coat(float3 c) { float m = max(c.r, max(c.g, c.b)), s = saturate((m - min(c.r, min(c.g, c.b))) / max(m, .001) * 1.7); return lerp(c, c * Tint.rgb, Tint.w > 1.5 ? 1 : s * Tint.w); }
float3 Lin(uint c) { float3 s = float3(c & 255, (c >> 8) & 255, (c >> 16) & 255) / 255.0; return pow(abs(s), 2.2); }

// ---------------------------------------------------------------- fur skinning
struct Strand { uint bi, bw, c0w, c1r, n; };
StructuredBuffer<Strand> Strands : register(t1);
ByteAddressBuffer Points : register(t2);
RWStructuredBuffer<float4> Out : register(u0);
cbuffer Groom : register(b1) { float4 Lo, Size; uint4 Count; };

float3 S8(uint n) { return float3(int3(n << 24, n << 16, n << 8) >> 24) / 127.0; }
uint PackN(float3 n, float wet) { uint3 u = uint3(saturate(n * .5 + .5) * 511 + .5); return u.x | (u.y << 9) | (u.z << 18) | ((uint)(saturate(wet) * 31 + .5) << 27); }
float3 UnpackN(uint u) { return float3(u & 511, (u >> 9) & 511, (u >> 18) & 511) / 255.5 - 1; }
float Hash3(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }

[numthreads(64, 1, 1)]
void SkinFurCS(uint3 id : SV_DispatchThreadID) {
    uint s = id.x, P = Count.y;
    if (s >= Count.x) return;
    Strand st = Strands[s];
    float4 a, b, c, lagw;
    Blend(st.bi, st.bw, a, b, c, lagw); float3 lag = lagw.xyz;
    float3 n0 = S8(st.n), n = normalize(float3(dot(a.xyz, n0), dot(b.xyz, n0), dot(c.xyz, n0)));
    lag -= n * min(dot(lag, n), 0) * .85;      // hair is not pushed into the body
    float rnd = (st.c1r >> 24) / 255.0;
    float wet = saturate(lagw.w * (.7 + .6 * rnd)); float3 gather = 0;
    float3 root = 0, prev = 0, prevRest = 0;
    for (uint i = 0; i < P; ++i) {
        uint at = (s * P + i) * 6, w = at & ~3u; uint2 d = Points.Load2(w);
        uint3 q = (at & 2) ? uint3(d.x >> 16, d.y & 65535, d.y >> 16) : uint3(d.x & 65535, d.x >> 16, d.y & 65535);
        float3 rest = Lo.xyz + q / 65535.0 * Size.xyz, p = Xf(a, b, c, rest);
        if (i == 0) {
            root = p; prev = p;
            if (wet > .01) { float3 cell = floor(rest / .030), d = (cell + .5 + (float3(Hash3(cell), Hash3(cell + 7), Hash3(cell + 13)) - .5) * .5) * .030 - rest; gather = float3(dot(a.xyz, d), dot(b.xyz, d), dot(c.xyz, d)); gather -= n * dot(gather, n); }
        }
        else {
            float t = i / (P - 1.0), len = distance(rest, prevRest);
            float3 sway = float3(sin(Eye.w * 1.3 + root.x * 9 + rnd * 2), 0, cos(Eye.w * 1.1 + root.x * 7)) * Misc.w;
            float3 tgt = p + (lag * (.8 + .4 * rnd) + sway) * t * t * saturate(distance(p, root) / .05) ;
            float3 seg = tgt - prev;
            if (wet > .01) {   // wet hair lies flat, hangs down, and draws together into points
                float k = wet * saturate(len * (P - 1) / .018); seg -= n * max(dot(seg, n), 0) * .80 * k; seg += gather * k * 2.6 / (P - 1.0); seg.z -= len * .45 * k * t;
                float into = dot(seg, n) - len * .06; seg -= n * min(into, 0) * k; }
            p = prev + normalize(seg) * len; // strands bend but keep their length
        }
        if (i) p.z = max(p.z, min(root.z, KeyDir.w + .003 + .010 * rnd));   // hair lies on the floor, not through it
        prev = p; prevRest = rest;
        Out[s * P + i] = float4(p, asfloat(PackN(n, wet)));
    }
}

// ---------------------------------------------------------------- lighting
Texture2D<float> ShadowMap : register(t4);
SamplerComparisonState ShadowCmp : register(s0);
SamplerState Linear : register(s1);
SamplerState Clamped : register(s2);

float3 LightUV(float3 p) { float4 l = mul(LightProj, float4(p, 1)); return float3(l.xy * float2(.5, -.5) + .5, l.z); }
// Light through fur fades with the depth of hair in front, instead of cutting off.
float FurShadow(float3 p, float sigma, float spread) {
    float3 l = LightUV(p); float s = 0, tx = spread / Misc.x;
    static const float2 o[5] = {{0, 0}, {.9, .4}, {-.4, .9}, {-.9, -.4}, {.4, -.9}};
    [unroll] for (int i = 0; i < 5; ++i)
        s += exp(-max(l.z - ShadowMap.SampleLevel(Linear, l.xy + o[i] * tx, 0) - .002, 0) * sigma);
    return s / 5;
}
float3 Sky(float3 d) {
    float3 c = lerp(GroundCol.rgb, SkyCol.rgb, smoothstep(-.35, .5, d.z));
    float2 w = float2(dot(d, normalize(float3(.8, -.1, -.1))), d.z);          // large soft window
    float box = smoothstep(.80, .90, dot(d, KeyDir.xyz));
    return c + KeyCol.rgb * box * 1.6 + SkyCol.rgb * .5 * smoothstep(.93, .97, w.x);
}
float Contact(float3 p) { return lerp(.45, 1, smoothstep(0, .16, p.z - KeyDir.w)); }
float3 Tone(float3 c) {   // filmic curve, then sRGB, because the desktop blends in sRGB
    c = max(c, 0) * .82; c = (c * (2.51 * c + .03)) / (c * (2.43 * c + .59) + .14);
    c = saturate(c); return c <= .0031308 ? c * 12.92 : 1.055 * pow(abs(c), 1 / 2.4) - .055;
}

// ---------------------------------------------------------------- fur drawing
StructuredBuffer<float4> Skinned : register(t3);
struct FurV { float4 pos : SV_Position; float3 wp : P; float3 tan : T; nointerpolation float3 n : N; float3 col : C; float4 k : K; };

FurV FurAt(uint vid, float4x4 vp, bool shadow) {
    uint P = Count.y, s = vid / (2 * P), i = (vid / 2) % P;
    float side = (vid & 1) ? 1 : -1;
    Strand st = Strands[s];
    float4 q = Skinned[s * P + i];
    float3 a = Skinned[s * P + (i ? i - 1 : 0)].xyz, b = Skinned[s * P + min(i + 1, P - 1)].xyz;
    float t = i / (P - 1.0), rnd = (st.c1r >> 24) / 255.0;
    FurV o; o.wp = q.xyz; o.tan = normalize(b - a); o.n = normalize(UnpackN(asuint(q.w)));
    float width = Fur.x * ((st.c0w >> 24) / 255.0) * (1 - .72 * t * t) * (.75 + .5 * rnd);
    float px = width * Fur.z, use = shadow ? width * 1.6 : max(px, Fur.y) / Fur.z;
    float3 view = shadow ? -KeyDir.xyz : normalize(q.xyz - Eye.xyz);
    float3 sd = cross(o.tan, view); sd /= max(length(sd), 1e-4);
    o.pos = mul(vp, float4(q.xyz + sd * side * use * .5, 1));
    float3 c = lerp(Lin(st.c0w), Lin(st.c1r), t);
    o.col = Coat(c) * (.90 + .20 * rnd);
    float wet = (asuint(q.w) >> 27) / 31.0; o.col *= lerp(1, lerp(.34, .56, saturate(min(o.col.r, o.col.b) * 1.4)), wet);   // white hair darkens less
    o.k = float4(t, saturate(px / max(px, Fur.y)), rnd, wet);
    return o;
}
FurV FurVS(uint vid : SV_VertexID) { return FurAt(vid, ViewProj, false); }
float4 FurShadowVS(uint vid : SV_VertexID) : SV_Position { return FurAt(vid, LightProj, true).pos; }

float4 FurPS(FurV i, out uint cov : SV_Coverage) : SV_Target {
    // Hairs thinner than a pixel cover only some of its samples.
    float a = i.k.y * 4 + frac(i.k.z * 61.7 + dot(i.pos.xy, float2(.7549, .5698))) - .02;
    uint n = (uint)clamp(a, 0, 4), r = (uint)(i.k.z * 251 + i.pos.x + i.pos.y * 3) & 3, m = (1u << n) - 1;
    cov = ((m << r) | (m >> (4 - r))) & 15;
    if (!cov) discard;
    float3 T = normalize(i.tan), N = i.n, V = normalize(Eye.xyz - i.wp), L = KeyDir.xyz;
    float t = i.k.x, tl = dot(T, L), tv = dot(T, V), sl = sqrt(saturate(1 - tl * tl)), sv = sqrt(saturate(1 - tv * tv));
    float wrap = saturate((dot(N, L) + .35) / 1.35);
    float sh = FurShadow(i.wp, 26, 2.0);
    float3 col = i.col, deep = col * col / max(max(col.r, max(col.g, col.b)), .05);
    float ao = lerp(.36, 1, saturate(t * 1.15)) * Contact(i.wp);
    float diff = lerp(sl, 1, .35) * wrap;
    float3 c = lerp(deep, col, .35 + .65 * t) * diff * sh * KeyCol.rgb;
    c += col * ao * lerp(GroundCol.rgb, SkyCol.rgb, N.z * .5 + .5);
    // Two highlights: a pale one off the surface, and a coloured one from inside the hair.
    float j = (i.k.z - .5) * .16;
    float p1 = sl * sv - tl * tv, sp = pow(saturate(p1 * cos(.10 + j) - sin(.10 + j) * abs(tl)), 60);
    float s2 = pow(saturate(p1 * cos(-.16 + j) - sin(-.16 + j) * tl), 14);
    c += KeyCol.rgb * sh * wrap * (sp * (.050 + .30 * i.k.w) + s2 * .26 * col) * saturate(t * 2);
    // Light showing through the edge of the coat
    float edge = pow(1 - saturate(dot(N, V)), 3), back = saturate(dot(-V, RimDir.xyz) * .5 + .5);
    c += (col * .75 + .02) * RimDir.w * .5 * edge * t * ao * (back * saturate(dot(N, RimDir.xyz) + .5));
    return float4(Tone(c), 1);
}

// ---------------------------------------------------------------- skin, eyes, nose, props
struct MeshIn { float3 p : POSITION; float3 n : NORMAL; float4 c : COLOR; uint bi : BONES; uint bw : WEIGHTS; };
struct MeshV { float4 pos : SV_Position; float3 wp : P; float3 n : N; float3 col : C; float3 rp : R; float3 rn : Q; nointerpolation uint mat : M; };
// Balloons, drops and scraps (bones 82 to 84) start at 1328, 1392 and 1792, and carry their colour in lag.
// Treats share one mesh per kind (bones 71 to 74) and each copy has its own bone from 128 on. Snow (bone 81) does the same from 928.
void MeshBlend(MeshIn v, uint n, out float4 a, out float4 b, out float4 c, out float3 col) {
    col = 1; uint i = v.bi & 255; float4 lag;
    if (i >= 71 && i <= 74) { Bone k = Bones[128 + n * 4 + i - 71]; a = k.r0; b = k.r1; c = k.r2; }
    else if (i == 81) { Bone k = Bones[928 + n]; a = k.r0; b = k.r1; c = k.r2; }
    else if (i >= 82 && i <= 84) { Bone k = Bones[(i == 82 ? 1328 : i == 83 ? 1392 : 1792) + n]; a = k.r0; b = k.r1; c = k.r2; col = k.lag.xyz; }
    else { Blend(v.bi, v.bw, a, b, c, lag); if ((uint)(v.c.a * 255 + .5) == 0) col = 1 - .4 * lag.w; }
}
MeshV MeshVS(MeshIn v, uint n : SV_InstanceID) {
    float4 a, b, c; float3 tone; MeshBlend(v, n, a, b, c, tone); uint kind = v.bi & 255; if (kind >= 82 && kind <= 84) v.n /= a.xyz * a.xyz + b.xyz * b.xyz + c.xyz * c.xyz;   // these are stretched and flattened
    MeshV o; o.wp = Xf(a, b, c, v.p); o.n = float3(dot(a.xyz, v.n), dot(b.xyz, v.n), dot(c.xyz, v.n));
    if (o.wp.z < KeyDir.w + .003 && v.bi != 0xFFFFFFFF) o.wp.z = KeyDir.w + .003;
    o.pos = mul(ViewProj, float4(o.wp, 1)); o.col = pow(abs(v.c.rgb), 2.2) * tone; o.rp = v.p; o.rn = v.n; o.mat = (uint)(v.c.a * 255 + .5);
    return o;
}
float4 MeshShadowVS(MeshIn v, uint n : SV_InstanceID) : SV_Position {
    float4 a, b, c; float3 tone; MeshBlend(v, n, a, b, c, tone); return mul(LightProj, float4(Xf(a, b, c, v.p), 1));
}
float H(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
float Cell(float3 p) {   // pebbled leather
    float3 b = floor(p), f = p - b; float d = 1;
    for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z) {
        float3 g = float3(x, y, z), q = g + float3(H(b + g), H(b + g + 7), H(b + g + 13)) * .8 - f; d = min(d, dot(q, q)); }
    return sqrt(d);
}
float GGX(float nh, float r) { float a = r * r, d = nh * nh * (a * a - 1) + 1; return a * a / (3.14159 * d * d); }

float4 MeshPS(MeshV i) : SV_Target {
    float3 N = normalize(i.n), V = normalize(Eye.xyz - i.wp), L = KeyDir.xyz, col = i.col;
    if (i.mat == 0 || i.mat == 5) col = Coat(col);
    float rough = .6, spec = .03, coat = 0, sh = FurShadow(i.wp, 40, 1.5), ao = Contact(i.wp);
    if (i.mat == 0) { ao *= .55; }
    if (i.mat == 2) {
        float e = .00008, k = 1500; float c0 = Cell(i.rp * k);
        float3 g = float3(Cell((i.rp + float3(e, 0, 0)) * k), Cell((i.rp + float3(0, e, 0)) * k), Cell((i.rp + float3(0, 0, e)) * k)) - c0;
        N = normalize(N + g * .75); rough = .38; spec = .05; coat = .35 * Misc.z; col *= .7 + .6 * c0;
    }
    if (i.mat == 3) { rough = .3; spec = .045; }
    if (i.mat == 4) { rough = .30; spec = .045; coat = .5 * Misc.z; sh = lerp(sh, 1, .25); }
    if (i.mat == 5) { bool rim = max(col.r, col.g) < .03; rough = rim ? .34 : .75; spec = rim ? .05 : .02; ao *= .7; }   // the bare rim is moist
    if (i.mat >= 6) sh = max(sh, distance(i.wp.xy, float2(Lo.w, Size.w)) > .85 ? 1 : sh);   // beyond the shadow map
    if (i.mat == 6 || i.mat == 11) { float k = i.mat == 6 ? 2600 : 1500; float3 q = i.rp * k; N = normalize(N + (float3(H(floor(q)), H(floor(q + 9)), H(floor(q + 17))) - .5) * .9); rough = .9; spec = .02; col *= .85 + .3 * H(floor(q * .7)); col += col * pow(1 - saturate(dot(N, V)), 3) * .7; }
    if (i.mat == 7) { rough = .34; spec = .04; }
    if (i.mat == 8) { rough = .22; spec = .05; coat = .8; }
    if (i.mat == 10) { float c0 = Cell(i.rp * 520); N = normalize(N + (float3(H(floor(i.rp * 900)), H(floor(i.rp * 900 + 5)), H(floor(i.rp * 900 + 11))) - .5) * .6); rough = .8; col *= .65 + .6 * c0; }
    if (i.mat == 12) { float3 q = i.rp * 700; N = normalize(N + (float3(H(floor(q)), H(floor(q + 7)), H(floor(q + 15))) - .5) * .45); rough = .85; spec = .03; ao = lerp(ao, 1, .5); sh = lerp(sh, 1, .35); col *= .93 + .12 * H(floor(q * .5)); }   // light scatters inside snow
    if (i.mat == 13) { rough = .20; spec = .05; coat = .7; ao = lerp(ao, 1, .4); }
    if (i.mat == 14) {   // a drop: bright on the side away from the light, where the light comes out
        float3 R = reflect(-V, N); float f = .03 + .97 * pow(1 - saturate(dot(N, V)), 4);
        return float4(Tone(col * (.42 + .75 * saturate(.5 - dot(N, L) * .6)) + Sky(R) * f * .8 + KeyCol.rgb * smoothstep(.93, .98, dot(R, L)) * 1.4), 1);
    }
    if (i.mat == 9) {   // water: rings spread from where the tongue touches
        float2 d = i.rp.xy - float2(.02, 0); float r = length(d) * 160, a = Misc.z * .10 + .012;
        N = normalize(float3(-normalize(d + 1e-5) * cos(r - Eye.w * 13) * a + .012 * sin(i.rp.yx * 90 + Eye.w * 1.7), 1)); float3 R = reflect(-V, N); float f = .04 + .96 * pow(1 - saturate(dot(N, V)), 4);
        return float4(Tone(col * (.7 + .5 * sh) + Sky(R) * f + KeyCol.rgb * smoothstep(.985, .996, dot(R, L)) * 1.5), 1);
    }
    if (i.mat == 1) {
        // Bone rows rotate rest directions, so the gaze axis is recovered from the rest normal.
        float side = i.rp.y > 0 ? 1 : -1;
        float3 g = normalize(float3(1, .42 * side, .02)), n = normalize(i.rn);
        float ang = degrees(acos(saturate(dot(n, g)))), az = atan2(n.z, dot(n, normalize(cross(float3(0, 0, 1), g))));
        float fib = sin(az * 41) * .5 + sin(az * 67 + 1.7) * .3 + sin(az * 23 + ang * .12) * .4;
        float3 iris = col * (1.55 - ang / 50) * (1 + .30 * fib) + col * 1.3 * saturate(dot(normalize(i.n), -L) * .4 + .25);
        iris *= smoothstep(17, 20, ang) * .97 + .03;                         // pupil
        iris *= 1 - .88 * smoothstep(34, 45, ang);                             // dark outer ring
        col = lerp(iris, float3(.115, .078, .062), smoothstep(50, 57, ang));
        float lid = smoothstep(-.1, .75, N.z);                                 // shade from the upper lid
        float3 R = reflect(-V, N); float f = .025 + .975 * pow(1 - saturate(dot(N, V)), 5);
        float3 c = col * (saturate(dot(N, L) * .6 + .4) * KeyCol.rgb * .75 + SkyCol.rgb * .8) * (1 - .72 * lid);
        c += Sky(R) * f * .9 + KeyCol.rgb * smoothstep(.958, .986, dot(R, normalize(L + float3(0, -.55, -.10)))) * .85;
        return float4(Tone(c), 1);
    }
    float nl = saturate(dot(N, L)), nv = saturate(dot(N, V)); float3 Hf = normalize(L + V);
    float3 c = col * (nl * sh * KeyCol.rgb + ao * lerp(GroundCol.rgb, SkyCol.rgb, N.z * .5 + .5));
    if (i.mat == 13) c += col * KeyCol.rgb * (.10 + .30 * saturate(.35 - dot(N, L)));   // light passes through the thin rubber and the water
    float f = spec + (1 - spec) * pow(1 - saturate(dot(V, Hf)), 5), fe = spec + (1 - spec) * pow(1 - nv, 5) * (1 - rough);
    c += KeyCol.rgb * sh * nl * GGX(saturate(dot(N, Hf)), rough) * f * .25;
    float3 R = reflect(-V, N);
    c += Sky(R) * fe * ao * (1 - rough) + coat * ao * (Sky(R) * .10 + KeyCol.rgb * sh * GGX(saturate(dot(N, Hf)), .16) * .012);
    return float4(Tone(c), 1);
}

// ---------------------------------------------------------------- floor shadow
struct FloorV { float4 pos : SV_Position; float3 wp : P; };
FloorV FloorVS(uint id : SV_VertexID) {
    float2 q = float2(id & 1, id >> 1) * 2 - 1; FloorV o;
    o.wp = float3(Lo.w + q.x * 12, Size.w + q.y * .8, 0); o.pos = mul(ViewProj, float4(o.wp, 1)); return o;
}
float4 FloorPS(FloorV i) : SV_Target {
    float3 l = LightUV(i.wp); float s = 0, w = 0;
    float r0 = frac(52.9829 * frac(dot(i.pos.xy, float2(.06711, .00584)))) * 6.283;
    [unroll] for (int k = 0; k < 24; ++k) {
        float r = sqrt((k + .5) / 24), a = k * 2.39996 + r0; float2 o = float2(cos(a), sin(a)) * r * .040;
        float d = l.z - ShadowMap.SampleLevel(Linear, l.xy + o, 0), g = 1 - r * .5;
        s += g * (d > .004 ? exp(-d * 1.6) : 0); w += g;
    }
    float c = 0;
    [unroll] for (int f = 0; f < 4; ++f) {
        float2 d = (i.wp.xy - Feet[f].xy) / float2(.050, .040);
        c = max(c, exp(-dot(d, d) * .9) * saturate(1 - Feet[f].w / .05)); }
    float2 e = (i.wp.xy - float2(Lo.w, Size.w)) / float2(1.05, .75);
    float a = saturate(1 - (1 - s / w * .50) * (1 - c * .55)) * saturate(1.4 - 1.4 * dot(e, e));
    [loop] for (int b = 0; b < 12; ++b) { if (Blobs[b].w <= 0) break; float2 d = (i.wp.xy - Blobs[b].xy) / max(Blobs[b].z, .001); a = 1 - (1 - a) * (1 - Blobs[b].w * exp(-dot(d, d) * 1.4)); }
    a *= Misc.y;
    return float4(0, 0, 0, a);
}

// ---------------------------------------------------------------- downsample to the final image
Texture2D Scene : register(t5);
float4 FullVS(uint id : SV_VertexID) : SV_Position { return float4(id == 1 ? 3 : -1, id == 2 ? -3 : 1, 0, 1); }
cbuffer Down : register(b2) { float4 Scale, Mask; };   // Mask: a window the dog is standing behind
float4 DownPS(float4 p : SV_Position) : SV_Target {
    if (p.x > Mask.x && p.x < Mask.z && p.y > Mask.y && p.y < Mask.w) return 0;
    float2 uv = p.xy * Scale.xy, o = Scale.zw;   // four bilinear taps over the source footprint
    return (Scene.SampleLevel(Clamped, uv + o, 0) + Scene.SampleLevel(Clamped, uv - o, 0)
          + Scene.SampleLevel(Clamped, uv + float2(o.x, -o.y), 0) + Scene.SampleLevel(Clamped, uv + float2(-o.x, o.y), 0)) * .25;
}
