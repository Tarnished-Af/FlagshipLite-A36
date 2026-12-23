/* What LLVM's builtins expect from their surroundings. */
#include <stdint.h>

/* Use the plain load/store-exclusive atomics, which every ARM64 CPU has. */
__attribute__((visibility("hidden"))) uint8_t __aarch64_have_lse_atomics = 0;

__attribute__((visibility("hidden"))) uintptr_t __stack_chk_guard = 0xa36b1a7e00ff0a0dUL;
__attribute__((visibility("hidden"), noreturn)) void __stack_chk_fail(void) { __builtin_trap(); }
