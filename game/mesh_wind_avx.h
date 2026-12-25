/* ====================================================================================
 *  mesh_wind_avx.h -- the trees' wind, eight corners at a time.
 *
 *  Every tree's corners are moved on the processor each frame, for the sun's map and for the
 *  picture: with a base in view that was the largest single function of the main thread on a
 *  Steam Deck. A corner's input (MeshWindUniqueInput) is eight floats' worth of bytes, so
 *  eight of them turned on their side are one register for each part.
 *
 *  The arithmetic is mesh_wind_unique_positions', operation for operation in its order and
 *  with nothing fused, so each corner comes out the same to the last bit, and
 *  OPENCNC3D_MESH_WIND_UNIQUE_VERIFY=1 compares it so. Compiled only where the build is for a
 *  processor that has the instructions (tools/linux/build-deck.sh).
 *  OPENCNC3D_MESH_WIND_AVX=0 uses the loop.
 * ==================================================================================== */
#ifndef OPENCNC3D_MESH_WIND_AVX_H
#define OPENCNC3D_MESH_WIND_AVX_H
#if defined(__AVX2__)
#include <immintrin.h>

struct MeshWindAvxArgs {
    float cx, cz, rc, rs, ground, ylift, lean, A1, B1, A2, B2, windX, windZ, flutter, fillY;
    const float* extraMat;
};

/* Eight rows of eight floats, turned on their side. */
static inline void mesh_wind_avx_turn(__m256 r[8])
{
    const __m256 a0 = _mm256_unpacklo_ps(r[0], r[1]), a1 = _mm256_unpackhi_ps(r[0], r[1]);
    const __m256 a2 = _mm256_unpacklo_ps(r[2], r[3]), a3 = _mm256_unpackhi_ps(r[2], r[3]);
    const __m256 a4 = _mm256_unpacklo_ps(r[4], r[5]), a5 = _mm256_unpackhi_ps(r[4], r[5]);
    const __m256 a6 = _mm256_unpacklo_ps(r[6], r[7]), a7 = _mm256_unpackhi_ps(r[6], r[7]);
    const __m256 b0 = _mm256_shuffle_ps(a0, a2, 0x44), b1 = _mm256_shuffle_ps(a0, a2, 0xEE);
    const __m256 b2 = _mm256_shuffle_ps(a1, a3, 0x44), b3 = _mm256_shuffle_ps(a1, a3, 0xEE);
    const __m256 b4 = _mm256_shuffle_ps(a4, a6, 0x44), b5 = _mm256_shuffle_ps(a4, a6, 0xEE);
    const __m256 b6 = _mm256_shuffle_ps(a5, a7, 0x44), b7 = _mm256_shuffle_ps(a5, a7, 0xEE);
    r[0] = _mm256_permute2f128_ps(b0, b4, 0x20); r[1] = _mm256_permute2f128_ps(b1, b5, 0x20);
    r[2] = _mm256_permute2f128_ps(b2, b6, 0x20); r[3] = _mm256_permute2f128_ps(b3, b7, 0x20);
    r[4] = _mm256_permute2f128_ps(b0, b4, 0x31); r[5] = _mm256_permute2f128_ps(b1, b5, 0x31);
    r[6] = _mm256_permute2f128_ps(b2, b6, 0x31); r[7] = _mm256_permute2f128_ps(b3, b7, 0x31);
}

/* `count` inputs of 32 bytes to `out`, four floats a corner (x, y, z, nothing), and their box.
   Both arrays are read and written in whole eights: `out` has room for count rounded up. */
static void mesh_wind_avx(const void* inputs, size_t count, const MeshWindAvxArgs& A,
                          float* out, float* low, float* high)
{
    const float* in = (const float*)inputs;
    const __m256 one255 = _mm256_set1_ps(1.0f / 255.0f), scale = _mm256_set1_ps(MODEL_SCALE);
    const __m256 zero = _mm256_setzero_ps(), k1024 = _mm256_set1_ps(1024.0f), fill = _mm256_set1_ps(A.fillY);
    const __m256 rc = _mm256_set1_ps(A.rc), rs = _mm256_set1_ps(A.rs), sign = _mm256_set1_ps(-0.0f);
    const __m256i byte = _mm256_set1_epi32(255);
    const bool sway = A.lean > -1.0e30f;
    __m256 M[12];
    if (A.extraMat) for (int i = 0; i < 12; i++) M[i] = _mm256_set1_ps(A.extraMat[i]);
    __m256 lo[3], hi[3];
    #define MWA(op, a, b) _mm256_##op##_ps(a, b)
    #define MWS(f) _mm256_set1_ps(f)
    for (size_t at = 0; at < count; at += 8) {
        float tail[64];
        const float* src = in + at * 8;
        const size_t n = count - at < 8 ? count - at : 8;
        if (n < 8) {                       /* the last few, the first of them repeated */
            for (size_t i = 0; i < 8; i++) memcpy(tail + i * 8, src + (i < n ? i : 0) * 8, 32);
            src = tail;
        }
        __m256 r[8];
        for (int i = 0; i < 8; i++) r[i] = _mm256_loadu_ps(src + i * 8);
        mesh_wind_avx_turn(r);
        __m256 vx = r[0], vy = r[1], vz = r[2];
        if (sway) {
            const __m256i w = _mm256_castps_si256(r[7]), none = _mm256_setzero_si256();
            const __m256i w1 = _mm256_and_si256(_mm256_srli_epi32(w, 8), byte);
            const __m256 rigid = _mm256_castsi256_ps(_mm256_cmpeq_epi32(_mm256_and_si256(_mm256_srli_epi32(w, 16), byte), none));
            const __m256 still = _mm256_castsi256_ps(_mm256_or_si256(_mm256_cmpeq_epi32(w1, none),
                                    _mm256_cmpeq_epi32(_mm256_srli_epi32(w, 24), none)));
            const __m256 amount = MWA(mul, MWA(mul, MWS(A.lean), _mm256_cvtepi32_ps(_mm256_and_si256(w, byte))), one255);
            const __m256 bow = MWA(mul, MWA(mul, MWS(-0.6f), amount), amount);
            const __m256 beat = MWA(add, MWA(add, MWA(mul, MWS(A.A1), r[4]), MWA(mul, MWS(A.B1), r[3])),
                                    MWA(mul, MWS(0.55f), MWA(add, MWA(mul, MWS(A.A2), r[6]), MWA(mul, MWS(A.B2), r[5]))));
            const __m256 swing = MWA(mul, MWA(mul, MWA(mul, MWS(A.flutter), _mm256_cvtepi32_ps(w1)), one255), beat);
            const __m256 up = _mm256_blendv_ps(MWA(add, bow, swing), bow, still);
            vx = _mm256_blendv_ps(MWA(add, vx, MWA(mul, MWS(A.windX), amount)), vx, rigid);
            vy = _mm256_blendv_ps(MWA(add, vy, MWA(mul, k1024, up)), vy, rigid);
            vz = _mm256_blendv_ps(MWA(add, vz, MWA(mul, MWS(A.windZ), amount)), vz, rigid);
        }
        vy = _mm256_blendv_ps(vy, fill, _mm256_cmp_ps(vy, fill, _CMP_GT_OQ));
        if (A.extraMat) {
            #define MWROW(k) MWA(add, MWA(add, MWA(add, MWA(mul, M[k], vx), MWA(mul, M[k + 1], vy)), MWA(mul, M[k + 2], vz)), M[k + 3])
            const __m256 bx = MWROW(0), by = MWROW(4), bz = MWROW(8);
            #undef MWROW
            vx = bx; vy = by; vz = bz;
        }
        const __m256 mx = MWA(add, MWA(mul, vx, rc), MWA(mul, vz, rs));
        const __m256 mz = MWA(add, MWA(mul, _mm256_xor_ps(vx, sign), rs), MWA(mul, vz, rc));
        const __m256 px = MWA(add, MWA(add, MWS(A.cx), MWA(mul, mx, scale)), zero);
        const __m256 pz = MWA(add, MWA(add, MWS(A.cz), MWA(mul, mz, scale)), zero);
        const __m256 py = MWA(add, MWA(add, MWA(add, MWA(mul, vy, scale), zero), MWS(A.ylift)), MWS(A.ground));
        if (!at) { lo[0] = hi[0] = px; lo[1] = hi[1] = py; lo[2] = hi[2] = pz; }
        else {
            lo[0] = MWA(min, px, lo[0]); hi[0] = MWA(max, px, hi[0]);
            lo[1] = MWA(min, py, lo[1]); hi[1] = MWA(max, py, hi[1]);
            lo[2] = MWA(min, pz, lo[2]); hi[2] = MWA(max, pz, hi[2]);
        }
        const __m256 xy0 = _mm256_unpacklo_ps(px, py), xy1 = _mm256_unpackhi_ps(px, py);
        const __m256 z0 = _mm256_unpacklo_ps(pz, zero), z1 = _mm256_unpackhi_ps(pz, zero);
        const __m256 c0 = _mm256_shuffle_ps(xy0, z0, 0x44), c1 = _mm256_shuffle_ps(xy0, z0, 0xEE);
        const __m256 c2 = _mm256_shuffle_ps(xy1, z1, 0x44), c3 = _mm256_shuffle_ps(xy1, z1, 0xEE);
        float* o = out + at * 4;
        _mm_storeu_ps(o,      _mm256_castps256_ps128(c0));   _mm_storeu_ps(o + 4,  _mm256_castps256_ps128(c1));
        _mm_storeu_ps(o + 8,  _mm256_castps256_ps128(c2));   _mm_storeu_ps(o + 12, _mm256_castps256_ps128(c3));
        _mm_storeu_ps(o + 16, _mm256_extractf128_ps(c0, 1)); _mm_storeu_ps(o + 20, _mm256_extractf128_ps(c1, 1));
        _mm_storeu_ps(o + 24, _mm256_extractf128_ps(c2, 1)); _mm_storeu_ps(o + 28, _mm256_extractf128_ps(c3, 1));
    }
    #undef MWA
    #undef MWS
    for (int k = 0; k < 3; k++) {
        float a[8], b[8];
        _mm256_storeu_ps(a, lo[k]); _mm256_storeu_ps(b, hi[k]);
        low[k] = a[0]; high[k] = b[0];
        for (int i = 1; i < 8; i++) { if (a[i] < low[k]) low[k] = a[i]; if (b[i] > high[k]) high[k] = b[i]; }
    }
}

/* Each corner's own point out of `points` (four floats each), three floats a corner. */
static void mesh_wind_avx_gather(const float* points, const uint32_t* corner, size_t count, float* out)
{
    size_t i = 0;
    for (; i + 1 < count; i++)                   /* one float too many, the next corner's own */
        _mm_storeu_ps(out + i * 3, _mm_loadu_ps(points + (size_t)corner[i] * 4));
    for (; i < count; i++) memcpy(out + i * 3, points + (size_t)corner[i] * 4, 12);
}
static bool mesh_wind_avx_on(void)
{
    static const bool on = mesh_perf_switch("OPENCNC3D_MESH_WIND_AVX");
    return on;
}
#endif
#endif
