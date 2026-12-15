#define BAREMETAL_TIMECOUNTER 0x00
#define BAREMETAL_DELAY       0x72
#define BAREMETAL_KEYMASK     0x73

void baremetal_output(const char *str, uint64_t nbr);
uint64_t baremetal_system(uint64_t function, uint64_t var1, uint64_t var2);
