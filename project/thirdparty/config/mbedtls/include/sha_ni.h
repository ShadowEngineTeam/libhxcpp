// SHA-1, SHA-256 and SHA-512 with the SHA instructions of x86, for library/sha1.c, sha256.c and sha512.c, which call
// these only if sha_ni_supported() or sha512_ni_supported() finds them on the CPU.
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

// Only the newest compilers know the SHA-512 instructions, which are newer than the others
#if defined(__has_include)
#if __has_include(<sha512intrin.h>)
#define HXCPP_SHA512_NI
#endif
#endif
#if defined(_MSC_VER) && _MSC_VER >= 1940
#define HXCPP_SHA512_NI
#endif

#if defined(HXCPP_SHA512_NI)

#if defined(_MSC_VER) && !defined(__clang__)
#define SHA512_NI_TARGET
#define XSAVE_TARGET
#else
#define SHA512_NI_TARGET __attribute__((target("sha512,avx2")))
#define XSAVE_TARGET __attribute__((target("xsave")))
#endif

XSAVE_TARGET
static inline int sha512_ni_supported(void)
{
    static volatile int done = 0;
    static volatile int supported = 0;

    if (!done) {
        unsigned ecx1 = 0, ebx7 = 0, eax71 = 0;
#if defined(_MSC_VER)
        int regs[4];
        __cpuid(regs, 0);
        if (regs[0] >= 7) {
            __cpuid(regs, 1);
            ecx1 = (unsigned) regs[2];
            __cpuidex(regs, 7, 0);
            ebx7 = (unsigned) regs[1];
            if (regs[0] >= 1) {
                __cpuidex(regs, 7, 1);
                eax71 = (unsigned) regs[0];
            }
        }
#else
        unsigned eax, ebx, ecx, edx;
        if (__get_cpuid_max(0, 0) >= 7) {
            __cpuid(1, eax, ebx, ecx1, edx);
            __cpuid_count(7, 0, eax, ebx7, ecx, edx);
            if (eax >= 1) {
                __cpuid_count(7, 1, eax71, ebx, ecx, edx);
            }
        }
#endif
        // OSXSAVE, AVX2, SHA512, and an operating system that saves the AVX registers
        supported = (ecx1 >> 27 & 1) && (ebx7 >> 5 & 1) && (eax71 & 1) && (_xgetbv(0) & 6) == 6;
        done = 1;
    }

    return supported;
}

SHA512_NI_TARGET
static inline void sha512_ni_process(uint64_t state[8], const unsigned char data[128], const uint64_t k[80])
{
    const __m256i swap = _mm256_broadcastsi128_si256(_mm_set_epi8(8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7));
    const __m256i dcba = _mm256_permute4x64_epi64(_mm256_loadu_si256((const __m256i *) state), 0x1B);
    const __m256i hgfe = _mm256_permute4x64_epi64(_mm256_loadu_si256((const __m256i *) (state + 4)), 0x1B);
    const __m256i abef = _mm256_permute2x128_si256(hgfe, dcba, 0x31);
    const __m256i cdgh = _mm256_permute2x128_si256(hgfe, dcba, 0x20);
    __m256i s0 = abef, s1 = cdgh, w[4], t;

    for (int i = 0; i < 20; i++) {
        if (i < 4) {
            w[i] = _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i *) (data + 32 * i)), swap);
        } else {
            t = _mm256_blend_epi32(w[(i + 2) & 3], w[(i + 3) & 3], 0x03);
            t = _mm256_add_epi64(_mm256_sha512msg1_epi64(w[i & 3], _mm256_castsi256_si128(w[(i + 1) & 3])),
                                 _mm256_permute4x64_epi64(t, 0x39));
            w[i & 3] = _mm256_sha512msg2_epi64(t, w[(i + 3) & 3]);
        }
        t = _mm256_add_epi64(w[i & 3], _mm256_loadu_si256((const __m256i *) (k + 4 * i)));
        s1 = _mm256_sha512rnds2_epi64(s1, s0, _mm256_castsi256_si128(t));
        s0 = _mm256_sha512rnds2_epi64(s0, s1, _mm256_extracti128_si256(t, 1));
    }

    s0 = _mm256_add_epi64(s0, abef);
    s1 = _mm256_add_epi64(s1, cdgh);
    _mm256_storeu_si256((__m256i *) state, _mm256_permute4x64_epi64(_mm256_permute2x128_si256(s1, s0, 0x31), 0x1B));
    _mm256_storeu_si256((__m256i *) (state + 4), _mm256_permute4x64_epi64(_mm256_permute2x128_si256(s1, s0, 0x20), 0x1B));
}

#endif

#endif

#endif
