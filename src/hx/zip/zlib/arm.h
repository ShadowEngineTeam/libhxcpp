/* GCC has the four-register NEON loads for 32-bit ARM from version 14: before it, zlib-ng brings its own */
#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__) && __GNUC__ < 14
#undef ARM_NEON_HASLD4
#endif

/* Before GCC 13 the dot product and SHA3 intrinsics will not inline into armv8-a code, whatever the function's target */
#if defined(__aarch64__) && defined(__GNUC__) && !defined(__clang__) && __GNUC__ < 13
#undef ARM_NEON_DOTPROD
#undef ARM_PMULL_EOR3
#endif
