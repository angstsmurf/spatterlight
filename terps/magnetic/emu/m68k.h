/*
 * m68k.h -- a Motorola 68000.
 *
 * The code of the games is a subset of 68000 code that emu.c interprets.
 * But the Amiga and Atari ST releases of the Magnetic Windows games, and
 * the earlier releases that loader_68k.c reads, are ordinary programs for
 * the machine's own processor, so they need all of it. (amiga_music.c runs
 * the Amiga's music player on it too.) This is the whole user and
 * supervisor instruction set of the 68000 (not the 68010 or later), with
 * the condition codes as the chip computes them, including the ones the
 * manual leaves undefined. It doesn't count cycles and has no interrupts.
 *
 * Memory is one block that starts at address 0. Addresses are 24 bits. An
 * access outside the block is a bus error (but see empty_reads and io) and
 * a word or long access at an odd address is an address error, as on the
 * chip.
 *
 * Every exception is first offered to the hook. That is how a program's
 * calls to its host are caught: point them at an unimplemented opcode
 * (0xAxxx or 0xFxxx) and handle exception 10 or 11.
 */

#ifndef MAGNETIC_M68K_H
#define MAGNETIC_M68K_H

#include <stdint.h>

/* The condition codes, the low bits of the status register. */
#define M68K_C 0x01
#define M68K_V 0x02
#define M68K_Z 0x04
#define M68K_N 0x08
#define M68K_X 0x10
/* Supervisor and trace bits of the status register. */
#define M68K_S 0x2000
#define M68K_T 0x8000

/* Exception vectors. */
#define M68K_BUS_ERROR 2
#define M68K_ADDRESS_ERROR 3
#define M68K_ILLEGAL 4
#define M68K_DIVIDE_BY_ZERO 5
#define M68K_CHK 6
#define M68K_TRAPV 7
#define M68K_PRIVILEGE 8
#define M68K_TRACE 9
#define M68K_LINE_A 10
#define M68K_LINE_F 11
#define M68K_TRAP 32 /* TRAP #n is M68K_TRAP + n */

/* What m68k_run() returns, and the values of the state field. */
enum
{
	M68K_RUNNING, /* executed the number of instructions asked for */
	M68K_STOPPED, /* STOP instruction, or m68k_stop() */
	M68K_HALTED   /* a bus or address error while handling one */
};

struct m68k;

/* Called at an exception, before the processor acts on it. vector is the
   exception's number. For an illegal or unimplemented opcode or a privilege
   violation, pc is the address of the instruction and opcode its first
   word; for the others (TRAP, CHK, a division by zero), pc is the address
   of the next instruction. For a bus or address error, fault_address is
   the address that was accessed.

   Return 1 if the exception is dealt with: the processor goes on from pc
   with the registers as the hook left them. Return 0 to have the processor
   take the exception as the chip does, through the vector in memory. */
typedef int (*m68k_hook)(struct m68k *cpu, int vector);

/* Called, if set, for a data access outside memory, in place of the bus
   error: the registers of the machine's chips. size is 1, 2 or 4 bytes.
   For a write, value is what is written; for a read, return what is
   there. */
typedef uint32_t (*m68k_io)(struct m68k *cpu, uint32_t address, int size,
	uint32_t value, int write);

struct m68k
{
	uint32_t d[8];
	uint32_t a[8];          /* a[7] is the stack pointer in use */
	uint32_t pc;
	uint32_t other_sp;      /* the user stack pointer in supervisor mode
	                           and the supervisor one in user mode */
	uint16_t sr;
	uint16_t opcode;        /* first word of the current instruction */
	uint32_t opcode_pc;     /* and its address */
	uint32_t fault_address;
	uint8_t *mem;
	uint32_t mem_size;
	int state;
	m68k_hook hook;
	void *user;             /* for the hook's use */
	m68k_io io;
	/* Called, if set, after every instruction. It may call m68k_run. */
	void (*after)(struct m68k *cpu);
	int empty_reads;        /* if set, reading data from outside memory
	                           gives 0 and is no bus error: a program
	                           that reads through a stray pointer went
	                           unpunished on a machine with memory there.
	                           Writing and running code there still are
	                           errors */

	/* Private. */
	void *abort;
	int in_fault, no_trace, fault_write;
};

/* Sets up a processor with the given memory, which stays the caller's. All
   registers are 0, and it is in supervisor mode. */
void m68k_init(struct m68k *cpu, uint8_t *mem, uint32_t mem_size);

/* Executes up to count instructions. Returns M68K_RUNNING if it did them
   all, or else why it stopped. A stopped processor runs again if state is
   set back to M68K_RUNNING. */
int m68k_run(struct m68k *cpu, long count);

/* Makes m68k_run() return once the current instruction is done. For use
   from the hook. */
void m68k_stop(struct m68k *cpu);

/* Sets the whole status register, changing stack pointers if the
   supervisor bit changes. */
void m68k_set_sr(struct m68k *cpu, uint16_t sr);

/* Memory as the processor sees it: big-endian, and no error for an address
   outside it, which reads as 0. For the host's use. */
uint32_t m68k_peek8(const struct m68k *cpu, uint32_t address);
uint32_t m68k_peek16(const struct m68k *cpu, uint32_t address);
uint32_t m68k_peek32(const struct m68k *cpu, uint32_t address);
void m68k_poke8(struct m68k *cpu, uint32_t address, uint32_t value);
void m68k_poke16(struct m68k *cpu, uint32_t address, uint32_t value);
void m68k_poke32(struct m68k *cpu, uint32_t address, uint32_t value);

#endif
