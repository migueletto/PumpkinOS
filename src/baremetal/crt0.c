#include <stdint.h>

extern int main();

extern uint32_t __bss_start;
extern uint32_t __bss_stop;

static void zero_bss(void);

 // Ensure RSP is 16-byte aligned. SSE instructions such as
 // MOVAPS will #GP on the mis-aligned stack.
__attribute__((naked)) void _start(void) {
  __asm__ volatile (
    "pushq %%rbp\n\t"        // save rbp (callee-saved)
    "movq %%rsp, %%rbp\n\t"  // remember original RSP
    "andq $-16, %%rsp\n\t"   // ensure 16-byte alignment
    "call _start_c\n\t"      // CALL so RSP is 8-mod-16 inside _start_c
    "movq %%rbp, %%rsp\n\t"  // restore original RSP
    "popq %%rbp\n\t"         // restore rbp
    "ret\n\t"                // return to BareMetal OS
    ::: "memory"
  );
}

int _start_c() {
  zero_bss();
  int retval = main();
  return retval;
}

static void zero_bss(void) {
  for (uint32_t *z = &__bss_start; z < &__bss_stop; z++) {
    *z = 0;
  }
}
