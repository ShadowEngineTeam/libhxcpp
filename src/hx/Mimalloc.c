// mimalloc in place of the system malloc, built into the executable: its malloc, free and the rest are found
// before glibc's, so every library in the process allocates from it, ones loaded later with dlopen too
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Without NDEBUG mimalloc checks itself and fills freed memory, which is slow
#ifndef MI_DEBUG
#define MI_DEBUG 0
#endif
#define MI_MALLOC_OVERRIDE 1
// new and delete are left to libstdc++, or to a library that defines its own like hxluau's cffi, and reach mimalloc
// through malloc and free
#define MI_NO_OVERRIDE_CXX 1
// glibc's malloc_usable_size takes a void *, mimalloc's a const void *, which GCC and Clang warn of where one
// aliases the other. mi_heap_handle_is_valid lets a NULL heap through to _mi_heap_invalid, which always returns
// false, but GCC does not see that it does and warns of the profiler loads that follow writing through NULL. On
// 32-bit x86 the 64-bit statistics are only 4-byte aligned, which Clang warns makes their atomics slower.
#if defined(__clang__)
#pragma clang diagnostic push
#if __has_warning("-Wattribute-alias")
#pragma clang diagnostic ignored "-Wattribute-alias"
#endif
#pragma clang diagnostic ignored "-Watomic-alignment"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wattribute-alias"
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif
#include "static.c"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <dlfcn.h>

// A library opened with RTLD_DEEPBIND looks up symbols in itself and its own dependencies first, so it would
// take glibc's malloc and free while everything else uses mimalloc. The flag is dropped so it shares ours.
// The real dlopen is reached with a tail call: glibc reads its caller's return address to know whose
// RUNPATH and $ORIGIN to search, and that has to stay the library that called dlopen.
typedef void *(*DlopenFunc)(const char *, int);

static DlopenFunc hxRealDlopen(void)
{
   static DlopenFunc real = 0;
   if (!real)
      real = (DlopenFunc)dlsym(RTLD_NEXT, "dlopen");
   return real;
}

#if defined(__clang__)
#define HX_TAIL_CALL __attribute__((musttail))
#define HX_SIBLING_CALLS
#else
#define HX_TAIL_CALL
#define HX_SIBLING_CALLS __attribute__((optimize("O2", "optimize-sibling-calls")))
#endif

HX_SIBLING_CALLS __attribute__((visibility("default"))) void *dlopen(const char *file, int mode)
{
   DlopenFunc real = hxRealDlopen();
   HX_TAIL_CALL return real(file, mode & ~RTLD_DEEPBIND);
}
