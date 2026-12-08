/* Test-only capability masking in an isolated native test process. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <sys/auxv.h>
#include <asm/hwcap.h>
unsigned long getauxval(unsigned long type) {
    unsigned long (*next)(unsigned long) = dlsym(RTLD_NEXT, "getauxval");
    unsigned long value = next(type);
    return type == AT_HWCAP ? value & ~((unsigned long) HWCAP_ASIMD) : value;
}
