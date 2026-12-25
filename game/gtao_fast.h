/* ====================================================================================
 *  gtao_fast.h -- the occlusion search (FX_FS_GTAO_BODY) with less work for each sample.
 *
 *  The search looks at 24 places round every pixel and wants to know where in the world each
 *  lies. The shader it stands in for puts every one through the whole inverse camera matrix,
 *  which was the larger part of its cost on a Steam Deck. From an eye there is a shorter way
 *  to the same point: the line of sight through a pixel moves evenly from pixel to pixel, and
 *  the depth only says how far along it the surface is. So four vectors are worked out once
 *  a frame on the processor, everything is measured from the eye, and a sample is two
 *  additions along the line, a division and a subtraction. The angles whose cosine was taken
 *  are not needed either, the sine is there already; and a sample off the screen counts for
 *  nothing instead of being jumped round.
 *
 *  Slices, steps, noise, normals, falloff and the integral are the same, line for line. The
 *  picture is the same but for rounding. A camera without an eye point (a parallel
 *  projection) does not split up like this, and is given the original program.
 *  OPENCNC3D_GTAO_FAST=0 always takes the original.
 * ==================================================================================== */
#ifndef OPENCNC3D_GTAO_FAST_H
#define OPENCNC3D_GTAO_FAST_H

static GLuint g_gtaoFast = 0;
static bool g_gtaoFastTried = false;

static const char* GTAO_FAST_FS =
    "#version 120\n"
    "varying vec2 uv;\n"
    "uniform sampler2D uDepth;\n"
    "uniform sampler2D uGNorm;\n"
    "uniform int   uGNormOn;\n"
    "uniform vec2  uSize;\n"
    "uniform vec3  uRay0, uRayX, uRayY;\n"      /* from the eye through pixel (x,y): 0 + x X + y Y */
    "uniform vec2  uRayW;\n"                    /* and the surface at depth d: that over W.x + d W.y */
    "uniform float uRadius, uFalloff, uFrame, uRange, uSkyOnly;\n"
    "uniform int   uSlices, uSteps;\n"
    "float gtao_arc(float t, float nAng, float cosN, float sinN) {\n"
    "    return sign(t) * 0.25 * (cosN - cos(2.0 * t - nAng) + 2.0 * t * sinN);\n"
    "}\n"
    "vec2 gtao_pack(float z) {\n"
    "    float v = floor(clamp(z / uRange, 0.0, 1.0) * 65535.0 + 0.5);\n"
    "    float hi = floor(v / 256.0);\n"
    "    return vec2(hi, v - hi * 256.0) / 255.0;\n"
    "}\n"
    "float gtao_ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }\n"
    "float gtao_bayer2(vec2 a) { return mod(3.0 * a.x + 2.0 * a.y, 4.0); }\n"
    "float gtao_bayer4(vec2 p) { return 4.0 * gtao_bayer2(mod(p, 2.0)) + gtao_bayer2(mod(floor(p * 0.5), 2.0)); }\n"
    /* the surface at the middle of a pixel, from the eye */
    "vec3 at(vec2 q, float d) { return (uRay0 + q.x * uRayX + q.y * uRayY) / (uRayW.x + min(d, 0.999989) * uRayW.y); }\n"
    "vec3 near(vec2 q) { return at(q, texture2D(uDepth, q / uSize).r); }\n"
    /* the horizon a sample raises: lo where it counts for nothing */
    "float horizon(vec2 p, vec3 P, vec3 V, float lo, float fallInv) {\n"
    "    vec2 q = floor(p) + 0.5;\n"
    "    float d = texture2D(uDepth, q / uSize).r;\n"
    "    vec3 H = at(q, d) - P;\n"
    "    float hh = dot(H, H), inv = inversesqrt(max(hh, 1e-10));\n"
    "    float w = clamp((uRadius - hh * inv) * fallInv, 0.0, 1.0);\n"
    "    vec2 in2 = step(vec2(0.0), p) * step(p, uSize);\n"
    "    w = (d < 0.99999 && hh > 1e-10) ? w * in2.x * in2.y : 0.0;\n"
    "    return mix(lo, dot(H, V) * inv, w);\n"
    "}\n"
    "void main() {\n"
    "    vec2 px = floor(uv * uSize);\n"
    "    vec2 pc = px + 0.5;\n"
    "    float d = texture2D(uDepth, pc / uSize).r;\n"
    "    vec3 P = at(pc, d);\n"
    "    float dist = length(P);\n"
    "    vec2 zpk = gtao_pack(dist);\n"
    "    if (d >= 0.99999) { gl_FragColor = vec4(1.0, zpk, 1.0); return; }\n"
    "    vec3 V = P / -max(dist, 1e-5);\n"
    "    vec3 N = vec3(0.0);\n"
    "    bool haveN = false;\n"
    "    if (uGNormOn == 1) {\n"
    "        vec4 gn = texture2D(uGNorm, pc / uSize);\n"
    "        if (gn.a > 0.242 && gn.a < 0.25) { N = vec3(0.0, 1.0, 0.0); haveN = true; }\n"
    "        else if (gn.a > 0.30 && gn.a <= 0.75) {\n"
    "            vec3 g = gn.xyz * 2.0 - 1.0;\n"
    "            if (dot(g, g) > 0.01) { N = normalize(g); haveN = true; }\n"
    "        }\n"
    "    }\n"
    "    if (!haveN) {\n"
    "        vec3 Pr = near(pc + vec2(1.0, 0.0)), Pl = near(pc - vec2(1.0, 0.0));\n"
    "        vec3 Pu = near(pc + vec2(0.0, 1.0)), Pd = near(pc - vec2(0.0, 1.0));\n"
    "        vec3 ax = abs(dot(Pr - P, V)) < abs(dot(P - Pl, V)) ? Pr - P : P - Pl;\n"
    "        vec3 ay = abs(dot(Pu - P, V)) < abs(dot(P - Pd, V)) ? Pu - P : P - Pd;\n"
    "        N = normalize(cross(ax, ay));\n"
    "        if (dot(N, V) < 0.0) N = -N;\n"
    "    }\n"
    "    float invW = 1.0 / (uRayW.x + min(d, 0.999989) * uRayW.y);\n"
    "    float pw = length(uRayX * invW);\n"
    "    float rpx = min(uRadius / max(pw, 1e-6), 256.0);\n"
    "    if (rpx < 1.0) { gl_FragColor = vec4(1.0, zpk, 1.0); return; }\n"
    "    float noiseA = gtao_ign(px + 5.588238 * uFrame);\n"
    "    float noiseB = fract((gtao_bayer4(px) + 0.5) / 16.0 + 0.6180339887 * uFrame);\n"
    "    float minS = 1.3 / rpx;\n"
    "    float fallInv = 1.0 / max(uFalloff * uRadius, 1e-4);\n"
    "    float vis = 0.0, skyVis = 0.0, skyRef = 0.0;\n"
    "    for (int s = 0; s < 4; s++) {\n"
    "        if (s >= uSlices) break;\n"
    "        float phi = (float(s) + noiseA) * 3.14159265 / float(uSlices);\n"
    "        vec2 dir = vec2(cos(phi), sin(phi));\n"
    "        vec3 dirW = (dir.x * uRayX + dir.y * uRayY) * invW;\n"
    "        vec3 ortho = dirW - V * dot(dirW, V);\n"
    "        ortho /= max(length(ortho), 1e-6);\n"
    "        vec3 axis = cross(ortho, V);\n"
    "        vec3 projN = N - axis * dot(N, axis);\n"
    "        float projLen = length(projN);\n"
    "        float cosN = clamp(dot(projN, V) / max(projLen, 1e-4), 0.0, 1.0);\n"
    "        float side = sign(dot(ortho, projN));\n"
    "        float nAng = side * acos(cosN);\n"
    "        float sinN = side * sqrt(max(1.0 - cosN * cosN, 0.0));\n"
    "        float lowP = -sinN, lowM = sinN;\n"
    "        float hcP = lowP, hcM = lowM;\n"
    "        for (int j = 0; j < 8; j++) {\n"
    "            if (j >= uSteps) break;\n"
    "            float sN = (float(j) + noiseB) / float(uSteps);\n"
    "            sN = sN * sN + minS;\n"
    "            vec2 off = dir * (sN * rpx);\n"
    "            hcP = max(hcP, horizon(pc + off, P, V, lowP, fallInv));\n"
    "            hcM = max(hcM, horizon(pc - off, P, V, lowM, fallInv));\n"
    "        }\n"
    "        projLen = mix(projLen, 1.0, 0.05);\n"
    "        float h0 = -acos(clamp(hcM, -1.0, 1.0));\n"
    "        float h1 =  acos(clamp(hcP, -1.0, 1.0));\n"
    "        h0 = nAng + clamp(h0 - nAng, -1.5707963, 1.5707963);\n"
    "        h1 = nAng + clamp(h1 - nAng, -1.5707963, 1.5707963);\n"
    "        float i0 = (cosN + 2.0 * h0 * sinN - cos(2.0 * h0 - nAng)) * 0.25;\n"
    "        float i1 = (cosN + 2.0 * h1 * sinN - cos(2.0 * h1 - nAng)) * 0.25;\n"
    "        vis += projLen * (i0 + i1);\n"
    "        float uo = ortho.y, uvv = V.y;\n"
    "        if (uo * uo + uvv * uvv > 1e-6) {\n"
    "            float upA = atan(uo, uvv);\n"
    "            float sa = max(h0, upA - 1.5707963), sb = min(h1, upA + 1.5707963);\n"
    "            float ra = max(nAng - 1.5707963, upA - 1.5707963);\n"
    "            float rb = min(nAng + 1.5707963, upA + 1.5707963);\n"
    "            if (sb > sa) skyVis += projLen * max(gtao_arc(sb, nAng, cosN, sinN) - gtao_arc(sa, nAng, cosN, sinN), 0.0);\n"
    "            if (rb > ra) skyRef += projLen * max(gtao_arc(rb, nAng, cosN, sinN) - gtao_arc(ra, nAng, cosN, sinN), 0.0);\n"
    "        } else {\n"
    "            skyVis += projLen * (i0 + i1);\n"
    "            skyRef += projLen * (gtao_arc(nAng + 1.5707963, nAng, cosN, sinN) - gtao_arc(nAng - 1.5707963, nAng, cosN, sinN));\n"
    "        }\n"
    "    }\n"
    "    vis = clamp(vis / float(uSlices), 0.0, 1.0);\n"
    "    float skyK = 0.05 * float(uSlices);\n"
    "    float visSky = clamp((skyVis + skyK) / (skyRef + skyK), 0.0, 1.0);\n"
    "    vis = mix(vis, visSky, clamp(uSkyOnly, 0.0, 1.0));\n"
    "    gl_FragColor = vec4(vis, zpk, 1.0);\n"
    "}\n";

/* The program for this frame's camera, bound and given its four vectors; the original's name
   where the camera has no eye point or the switch says so (then nothing is bound). */
static GLuint gtao_fast_program(GLuint original, int w, int h, const float M[16], const float eye[3])
{
    static int wanted = -1;
    if (wanted < 0) { const char* e = getenv("OPENCNC3D_GTAO_FAST"); wanted = !(e && *e == '0'); }
    if (!wanted || w < 1 || h < 1) return original;
    /* clip = (2x/w-1, 2y/h-1, 2d-1, 1); the matrix takes it to a point times its own w */
    double k[4], x[4], y[4], d[4];
    for (int r = 0; r < 4; r++) {
        x[r] = 2.0 * M[r] / w;  y[r] = 2.0 * M[4 + r] / h;  d[r] = 2.0 * M[8 + r];
        k[r] = (double)M[12 + r] - M[r] - M[4 + r] - M[8 + r];
    }
    const double farW = fabs(k[3] + d[3]);
    if (!(farW > 1e-12) || fabs(x[3] * w) > 1e-4 * farW || fabs(y[3] * h) > 1e-4 * farW) return original;
    for (int r = 0; r < 3; r++) {
        /* measured from the eye the depth's own share has to vanish: within a hundredth of a cell */
        if (fabs(d[r] - eye[r] * d[3]) > 0.01 * farW) return original;
        k[r] -= eye[r] * k[3];
    }
    if (!g_gtaoFastTried) {
        g_gtaoFastTried = true;
        g_gtaoFast = fx_program(GTAO_FAST_FS, "gtao-fast");
    }
    if (!g_gtaoFast) return original;
    fx_glUseProgram(g_gtaoFast);
    fx_set3f(g_gtaoFast, "uRay0", (float)k[0], (float)k[1], (float)k[2]);
    fx_set3f(g_gtaoFast, "uRayX", (float)x[0], (float)x[1], (float)x[2]);
    fx_set3f(g_gtaoFast, "uRayY", (float)y[0], (float)y[1], (float)y[2]);
    fx_set2f(g_gtaoFast, "uRayW", (float)k[3], (float)d[3]);
    return g_gtaoFast;
}
static void gtao_fast_shutdown(void)
{
    if (g_gtaoFast) fx_glDeleteProgram(g_gtaoFast);
    g_gtaoFast = 0; g_gtaoFastTried = false;
}
#endif
