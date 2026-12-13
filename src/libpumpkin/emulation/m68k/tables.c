#include "m68kcpu.h"

void  (*m68ki_instruction_jump_table[0x10000])(m68k_state_t *m68k_state); /* opcode handler jump table */
unsigned char m68ki_cycles[5][0x10000]; /* Cycles used by CPU type */
