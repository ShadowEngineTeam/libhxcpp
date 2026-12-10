/* GCC has the four-register NEON loads for 32-bit ARM from version 14: before it, zlib-ng brings its own */
#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__) && __GNUC__ < 14
#undef ARM_NEON_HASLD4
#endif
