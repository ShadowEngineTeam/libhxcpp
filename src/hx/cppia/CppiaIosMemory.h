// The memory the cppia JIT's code is in on iOS, in place of sljit's own allocator, which needs functions iOS lacks.
//
// An app can only run code it made once a debugger was attached to it, as StikDebug and others do for sideloaded apps.
// iOS sets CS_DEBUGGED on it then, and it can map memory to run code from. From iOS 26, on an A15, M2 or newer, the
// debugger also has to prepare that memory, which it is asked for with StikDebug's universal.js protocol:
// https://github.com/StikDebug/StikJIT/blob/main/INTEGRATION.md
//
// The code is mapped twice, once to run and once to write, so nothing has to switch between the two.

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach.h>
#include <sys/mman.h>
#include <sys/sysctl.h>
#include <sys/ucontext.h>
#include <sys/utsname.h>

extern "C" int csops(pid_t pid, unsigned int ops, void *useraddr, size_t usersize);

// shortcut: all code has to fit in here, as a debugger only prepares it once. What doesn't fit stays interpreted
#define CHUNK_SIZE ((sljit_uw)16 << 20)

#define SLJIT_HAS_CHUNK_HEADER
#define SLJIT_HAS_EXECUTABLE_OFFSET

struct sljit_chunk_header { void *executable; };

static void *sIosCode = 0;
static sljit_chunk_header *sIosWritable = 0;
static bool sIosChunkUsed = false;

static sljit_chunk_header *alloc_chunk(sljit_uw inSize)
{
   if (!sIosWritable || sIosChunkUsed || inSize>CHUNK_SIZE)
      return 0;
   sIosChunkUsed = true;
   sIosWritable->executable = sIosCode;
   return sIosWritable;
}

static void free_chunk(void *, sljit_uw)
{
   sIosChunkUsed = false;
}

static pthread_mutex_t sIosCodeLock = PTHREAD_MUTEX_INITIALIZER;
#define SLJIT_ALLOCATOR_LOCK() pthread_mutex_lock(&sIosCodeLock)
#define SLJIT_ALLOCATOR_UNLOCK() pthread_mutex_unlock(&sIosCodeLock)

#include "sljit_src/allocator_src/sljitExecAllocatorCore.c"


namespace hx
{

#if defined(__aarch64__) || defined(__arm64__)

static const int sIosSignals[] = { SIGTRAP, SIGSEGV, SIGBUS, SIGILL };
static struct sigaction sIosOldActions[4];
static pthread_t sIosThread;

// Makes a request no debugger answered, or code that can not run, return 0 instead of crashing
static void onIosSignal(int inSignal, siginfo_t *, void *inContext)
{
   if (!pthread_equal(pthread_self(), sIosThread))
   {
      // Another thread's crash, which happens again for whoever handled it before
      for(int i=0;i<4;i++)
         if (sIosSignals[i]==inSignal)
            sigaction(inSignal, &sIosOldActions[i], 0);
      return;
   }
   ucontext_t *context = (ucontext_t *)inContext;
   context->uc_mcontext->__ss.__x[0] = 0;
   if (inSignal==SIGTRAP)
      context->uc_mcontext->__ss.__pc += 4;
   else
      context->uc_mcontext->__ss.__pc = context->uc_mcontext->__ss.__lr;
}

struct IosSignalGuard
{
   IosSignalGuard()
   {
      sIosThread = pthread_self();
      struct sigaction action;
      memset(&action, 0, sizeof(action));
      action.sa_sigaction = onIosSignal;
      action.sa_flags = SA_SIGINFO;
      for(int i=0;i<4;i++)
         sigaction(sIosSignals[i], &action, &sIosOldActions[i]);
   }
   ~IosSignalGuard()
   {
      for(int i=0;i<4;i++)
         sigaction(sIosSignals[i], &sIosOldActions[i], 0);
   }
};

// Command 0 detaches the debugger, and 1 prepares memory and returns its address
static void *askIosDebugger(size_t inCommand, void *inAddress, size_t inSize)
{
   register void *x0 __asm__("x0") = inAddress;
   register size_t x1 __asm__("x1") = inSize;
   register size_t x16 __asm__("x16") = inCommand;
   __asm__ volatile("brk #0xf00d" : "+r"(x0) : "r"(x1), "r"(x16) : "memory", "cc");
   return x0;
}

// Runs a function that returns 42 from the memory
static bool canRunIosCode(void *inCode, void *inWritable)
{
   static const unsigned int code[] = { 0x52800540, 0xd65f03c0 }; // mov w0, #42 and ret
   memcpy(inWritable, code, sizeof(code));
   __builtin___clear_cache((char *)inCode, (char *)inCode + sizeof(code));
   return ((int (*)())inCode)()==42;
}

#endif

#if !TARGET_OS_SIMULATOR

static bool isIosDebuggerAttached()
{
   int name[] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid() };
   struct kinfo_proc info;
   memset(&info, 0, sizeof(info));
   size_t size = sizeof(info);
   return sysctl(name, 4, &info, &size, 0, 0)==0 && (info.kp_proc.p_flag & P_TRACED);
}

// iPhone14,x and iPad14,x are the first with an A15 or M2. A device this does not know counts as newer
static bool doesIosNeedPreparing()
{
   if (__builtin_available(iOS 26.0, *))
   {
      struct utsname system;
      int major = 0;
      if (uname(&system)==0 && (sscanf(system.machine,"iPhone%d",&major)==1 || sscanf(system.machine,"iPad%d",&major)==1))
         return major>=14;
      return true;
   }
   return false;
}

#endif

static bool makeIosCodeMemory()
{
   bool prepare = false;
   #if !TARGET_OS_SIMULATOR
   const unsigned int CS_DEBUGGED = 0x10000000;
   unsigned int status = 0;
   if (csops(getpid(), 0, &status, sizeof(status))!=0 || !(status & CS_DEBUGGED))
      return false;
   prepare = doesIosNeedPreparing();
   if (prepare && !isIosDebuggerAttached())
      return false;
   #endif

   void *code = mmap(0, CHUNK_SIZE, PROT_READ | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
   if (code==MAP_FAILED)
      return false;

   #if defined(__aarch64__) || defined(__arm64__)
   IosSignalGuard guard;
   bool ok = !prepare || askIosDebugger(1, code, CHUNK_SIZE)==code;
   #else
   bool ok = true;
   #endif

   vm_address_t writable = 0;
   vm_prot_t current = 0;
   vm_prot_t most = 0;
   ok = ok && vm_remap(mach_task_self(), &writable, CHUNK_SIZE, 0, VM_FLAGS_ANYWHERE, mach_task_self(),
                       (vm_address_t)code, false, &current, &most, VM_INHERIT_NONE)==KERN_SUCCESS;
   ok = ok && vm_protect(mach_task_self(), writable, CHUNK_SIZE, false, VM_PROT_READ | VM_PROT_WRITE)==KERN_SUCCESS;

   #if defined(__aarch64__) || defined(__arm64__)
   if (prepare)
      askIosDebugger(0, 0, 0);
   ok = ok && canRunIosCode(code, (void *)writable);
   #endif

   if (!ok)
   {
      if (writable)
         vm_deallocate(mach_task_self(), writable, CHUNK_SIZE);
      munmap(code, CHUNK_SIZE);
      return false;
   }
   sIosCode = code;
   sIosWritable = (sljit_chunk_header *)writable;
   return true;
}

// Asked again until it works, as a debugger can be attached after the first scripts loaded
static bool canRunOnIos()
{
   SLJIT_ALLOCATOR_LOCK();
   bool result = sIosWritable || makeIosCodeMemory();
   SLJIT_ALLOCATOR_UNLOCK();
   return result;
}

}
