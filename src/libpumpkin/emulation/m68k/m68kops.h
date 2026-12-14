#ifndef M68KOPS__HEADER
#define M68KOPS__HEADER

/* ======================================================================== */
/* ============================ OPCODE HANDLERS =========================== */
/* ======================================================================== */

#define NUM_CPU_TYPES 5

/* Build the opcode handler table */
void m68ki_build_opcode_table(void);

void *m68k_get_instruction_jump_table(void);
void *m68k_get_cycles(uint32_t i);

//extern void (*m68ki_instruction_jump_table[0x10000])(m68k_state_t *m68k_state); /* opcode handler jump table */
//extern unsigned char m68ki_cycles[NUM_CPU_TYPES][0x10000];


/* ======================================================================== */
/* ============================== END OF FILE ============================= */
/* ======================================================================== */

#endif /* M68KOPS__HEADER */


