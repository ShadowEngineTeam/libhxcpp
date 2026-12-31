// SHA-1 and SHA-256 with the SHA instructions of x86, for library/sha1.c and library/sha256.c, which call
// these only if sha_ni_supported() finds them on the CPU.
#ifndef HXCPP_SHA_NI_H
#define HXCPP_SHA_NI_H

#if defined(__x86_64__) || defined(__i386__) || (defined(_M_X64) && !defined(_M_ARM64EC)) || defined(_M_IX86)
#define HXCPP_SHA_NI

#include <stdint.h>
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif

#if defined(_MSC_VER) && !defined(__clang__)
#define SHA_NI_TARGET
#else
#define SHA_NI_TARGET __attribute__((target("sha,ssse3,sse4.1")))
#endif

static inline int sha_ni_supported(void)
{
    // volatile keeps the two writes in this order, as in library/aesni.c
    static volatile int done = 0;
    static volatile int supported = 0;

    if (!done) {
#if defined(_MSC_VER)
        int leaf1[4], leaf7[4] = { 0, 0, 0, 0 };
        __cpuid(leaf1, 0);
        if (leaf1[0] >= 7) {
            __cpuidex(leaf7, 7, 0);
        }
        __cpuid(leaf1, 1);
        const unsigned ecx1 = (unsigned) leaf1[2], ebx7 = (unsigned) leaf7[1];
#else
        unsigned eax, ebx, edx, ecx1 = 0, ebx7 = 0;
        __get_cpuid(1, &eax, &ebx, &ecx1, &edx);
        if (__get_cpuid_max(0, 0) >= 7) {
            __cpuid_count(7, 0, eax, ebx7, ebx, edx);
        }
#endif
        // SSSE3, SSE4.1, SHA
        supported = (ecx1 >> 9 & 1) && (ecx1 >> 19 & 1) && (ebx7 >> 29 & 1);
        done = 1;
    }

    return supported;
}

SHA_NI_TARGET
static inline void sha256_ni_process(uint32_t state[8], const unsigned char data[64], const uint32_t k[64])
{
    const __m128i swap = _mm_set_epi8(12, 13, 14, 15, 8, 9, 10, 11, 4, 5, 6, 7, 0, 1, 2, 3);
    const __m128i cdab = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i *) state), 0xB1);
    const __m128i efgh = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i *) (state + 4)), 0x1B);
    const __m128i abef = _mm_alignr_epi8(cdab, efgh, 8);
    const __m128i cdgh = _mm_blend_epi16(efgh, cdab, 0xF0);
    __m128i s0 = abef, s1 = cdgh, w[4], t;

    for (int i = 0; i < 16; i++) {
        if (i < 4) {
            w[i] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *) (data + 16 * i)), swap);
        } else {
            t = _mm_add_epi32(_mm_sha256msg1_epu32(w[i & 3], w[(i + 1) & 3]),
                              _mm_alignr_epi8(w[(i + 3) & 3], w[(i + 2) & 3], 4));
            w[i & 3] = _mm_sha256msg2_epu32(t, w[(i + 3) & 3]);
        }
        t = _mm_add_epi32(w[i & 3], _mm_loadu_si128((const __m128i *) (k + 4 * i)));
        s1 = _mm_sha256rnds2_epu32(s1, s0, t);
        s0 = _mm_sha256rnds2_epu32(s0, s1, _mm_shuffle_epi32(t, 0x0E));
    }

    s0 = _mm_shuffle_epi32(_mm_add_epi32(s0, abef), 0x1B);
    s1 = _mm_shuffle_epi32(_mm_add_epi32(s1, cdgh), 0xB1);
    _mm_storeu_si128((__m128i *) state, _mm_blend_epi16(s0, s1, 0xF0));
    _mm_storeu_si128((__m128i *) (state + 4), _mm_alignr_epi8(s1, s0, 8));
}

SHA_NI_TARGET
static inline void sha1_ni_process(uint32_t state[5], const unsigned char data[64])
{
    const __m128i swap = _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
    const __m128i first = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i *) state), 0x1B);
    const __m128i e = _mm_set_epi32((int) state[4], 0, 0, 0);
    __m128i abcd = first, previous = first, w[4], t;

    for (int i = 0; i < 20; i++) {
        if (i < 4) {
            w[i] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *) (data + 16 * i)), swap);
        } else {
            t = _mm_xor_si128(_mm_sha1msg1_epu32(w[i & 3], w[(i + 1) & 3]), w[(i + 2) & 3]);
            w[i & 3] = _mm_sha1msg2_epu32(t, w[(i + 3) & 3]);
        }
        t = i == 0 ? _mm_add_epi32(e, w[0]) : _mm_sha1nexte_epu32(previous, w[i & 3]);
        previous = abcd;
        switch (i / 5) {
            case 0: abcd = _mm_sha1rnds4_epu32(abcd, t, 0); break;
            case 1: abcd = _mm_sha1rnds4_epu32(abcd, t, 1); break;
            case 2: abcd = _mm_sha1rnds4_epu32(abcd, t, 2); break;
            default: abcd = _mm_sha1rnds4_epu32(abcd, t, 3); break;
        }
    }

    _mm_storeu_si128((__m128i *) state, _mm_shuffle_epi32(_mm_add_epi32(abcd, first), 0x1B));
    state[4] = (uint32_t) _mm_extract_epi32(_mm_sha1nexte_epu32(previous, e), 3);
}

#endif

#endif
