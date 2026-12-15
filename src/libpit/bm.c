#include "sys.h"
#include "bm.h"

void baremetal_output(const char *str, uint64_t nbr) {
  __asm__ __volatile__ ("call *0x00100018" : : "S"(str), "c"(nbr));
}

uint64_t baremetal_system(uint64_t function, uint64_t var1, uint64_t var2) {
  uint64_t tlong;
  __asm__ __volatile__ ("call *0x00100040" : "=a"(tlong) : "c"(function), "a"(var1), "d"(var2));
  return tlong;
}
