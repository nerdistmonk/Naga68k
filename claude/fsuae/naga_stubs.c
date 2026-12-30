/* The rest of the emulator, not needed for integer instructions. */
#include <stdint.h>
void customreset(void) {}
void FPU_Reset(uint32_t *r) { (void) r; }
void FPU_Arithmetic(uint32_t a, uint32_t b) { (void) a; (void) b; }
void FPU_Scc(uint32_t a, uint32_t b) { (void) a; (void) b; }
void FPU_DBcc(uint32_t a, uint32_t b) { (void) a; (void) b; }
void FPU_Bcc(uint32_t a, uint32_t b, uint32_t c) { (void) a; (void) b; (void) c; }
void FPU_Trapcc(uint32_t a, uint32_t b, uint32_t c) { (void) a; (void) b; (void) c; }
void FPU_Save(uint32_t a) { (void) a; }
void FPU_Restore(uint32_t a) { (void) a; }
