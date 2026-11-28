/*
 * m68ktest.c -- runs the 68000 in Generic/m68k.c against the
 * SingleStepTests vectors (github.com/SingleStepTests/680x0, 68000/v1),
 * converted with m68ktest_convert.py.
 *
 *   m68ktest [-v] file.bin ...
 *
 * Each test is one instruction: registers and memory before, and after.
 * Tests that end in an address error are run but not compared: the chip
 * stacks a program counter and a status word there that depend on how far
 * its microcode had got, which this core doesn't model.
 *
 * Some vectors are wrong and are left out:
 *   - ASR of a negative number by more than the operand's width. The
 *     vectors clear C and X, but every bit shifted out is a copy of the
 *     sign, so both are set; the vectors agree where the count equals the
 *     width.
 *   - "e502 [ASL.b Q, D2] 1583" and "... 1761", whose results have nothing
 *     to do with their operands.
 *   - "80ef [DIVU (d16, A7), D0] 5745", a division by zero that stacks the
 *     address of the instruction itself where all the others stack that
 *     of the next one.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m68k.h"

#define MEM_SIZE 0x1000000
#define MAX_RAM 256

struct state
{
	uint32_t reg[19]; /* d0-d7, a0-a6, usp, ssp, sr, pc */
	uint32_t count, address[MAX_RAM];
	uint8_t value[MAX_RAM];
};

static int verbose, address_errors;

static int hook(struct m68k *cpu, int vector)
{
	(void)cpu;
	if (vector == M68K_ADDRESS_ERROR)
		address_errors++;
	return 0;
}

/* Whether a vector is one of those known to be wrong. */
static int known_wrong(const char *name, uint32_t opcode, const struct state *before)
{
	static const char *const names[] =
	{
		"e502 [ASL.b Q, D2] 1583",
		"e502 [ASL.b Q, D2] 1761",
		"80ef [DIVU (d16, A7), D0] 5745"
	};
	size_t i;

	for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		if (!strcmp(name, names[i]))
			return 1;
	if ((opcode & 0xf118) == 0xe000 && (opcode & 0xc0) != 0xc0 && (opcode & 0x20))
	{
		/* ASR Dx,Dy */
		unsigned bits = 8u << ((opcode >> 6) & 3);
		uint32_t count = before->reg[(opcode >> 9) & 7] & 63;
		uint32_t value = before->reg[opcode & 7];

		return count > bits && ((value >> (bits - 1)) & 1);
	}
	return 0;
}

static uint32_t get32(FILE *f)
{
	uint8_t b[4];

	if (fread(b, 1, 4, f) != 4)
		return 0;
	return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
}

static uint32_t get16(FILE *f)
{
	uint8_t b[2];

	if (fread(b, 1, 2, f) != 2)
		return 0;
	return (uint32_t)b[0] << 8 | b[1];
}

static int read_state(FILE *f, struct state *s)
{
	uint32_t i;

	for (i = 0; i < 19; i++)
		s->reg[i] = get32(f);
	s->count = get32(f);
	if (s->count > MAX_RAM)
		return 0;
	for (i = 0; i < s->count; i++)
	{
		s->address[i] = get32(f) & 0xffffff;
		s->value[i] = (uint8_t)fgetc(f);
	}
	return 1;
}

static const char *const reg_names[19] =
{
	"d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7",
	"a0", "a1", "a2", "a3", "a4", "a5", "a6", "usp", "ssp", "sr", "pc"
};

int main(int argc, char **argv)
{
	uint8_t *mem = calloc(1, MEM_SIZE);
	static struct state before, after;
	long total = 0, failed = 0, skipped = 0, wrong = 0;
	int arg;

	if (!mem)
		return 2;
	for (arg = 1; arg < argc; arg++)
	{
		FILE *f;
		long file_total = 0, file_failed = 0, file_skipped = 0, file_wrong = 0;

		if (!strcmp(argv[arg], "-v"))
		{
			verbose = 1;
			continue;
		}
		f = fopen(argv[arg], "rb");
		if (!f)
		{
			fprintf(stderr, "can't open %s\n", argv[arg]);
			return 2;
		}
		for (;;)
		{
			struct m68k cpu;
			char name[256];
			uint32_t length, prefetch[2], got[19], i, pc;
			int bad = 0, supervisor, faults = address_errors;

			length = get16(f);
			if (feof(f))
				break;
			if (length > 255 || fread(name, 1, length, f) != length)
				break;
			name[length] = 0;
			prefetch[0] = get16(f);
			prefetch[1] = get16(f);
			if (!read_state(f, &before) || !read_state(f, &after))
				break;

			m68k_init(&cpu, mem, MEM_SIZE);
			cpu.hook = hook;
			pc = before.reg[18];
			m68k_poke16(&cpu, pc, prefetch[0]);
			m68k_poke16(&cpu, pc + 2, prefetch[1]);
			for (i = 0; i < before.count; i++)
				mem[before.address[i]] = before.value[i];
			for (i = 0; i < 8; i++)
				cpu.d[i] = before.reg[i];
			for (i = 0; i < 7; i++)
				cpu.a[i] = before.reg[8 + i];
			cpu.sr = (uint16_t)before.reg[17];
			supervisor = (cpu.sr & M68K_S) != 0;
			cpu.a[7] = before.reg[supervisor ? 16 : 15];
			cpu.other_sp = before.reg[supervisor ? 15 : 16];
			cpu.pc = pc;

			m68k_run(&cpu, 1);

			for (i = 0; i < 8; i++)
				got[i] = cpu.d[i];
			for (i = 0; i < 7; i++)
				got[8 + i] = cpu.a[i];
			supervisor = (cpu.sr & M68K_S) != 0;
			got[15] = supervisor ? cpu.other_sp : cpu.a[7];
			got[16] = supervisor ? cpu.a[7] : cpu.other_sp;
			got[17] = cpu.sr;
			got[18] = cpu.pc;

			file_total++;
			if (address_errors != faults)
				file_skipped++;
			else if (known_wrong(name, prefetch[0], &before))
				file_wrong++;
			else
			{
				for (i = 0; i < 19; i++)
					if (got[i] != after.reg[i])
						bad = 1;
				for (i = 0; i < after.count; i++)
					if (mem[after.address[i]] != after.value[i])
						bad = 1;
				if (bad)
				{
					file_failed++;
					if (verbose && file_failed <= 5)
					{
						printf("  %s\n", name);
						for (i = 0; i < 19; i++)
							if (got[i] != after.reg[i])
								printf("    %s: was %08x, got %08x, want %08x\n", reg_names[i],
									before.reg[i], got[i], after.reg[i]);
						for (i = 0; i < after.count; i++)
							if (mem[after.address[i]] != after.value[i])
								printf("    [%06x]: got %02x, want %02x\n", after.address[i],
									mem[after.address[i]], after.value[i]);
					}
				}
			}

			m68k_poke32(&cpu, pc, 0);
			for (i = 0; i < before.count; i++)
				mem[before.address[i]] = 0;
			for (i = 0; i < after.count; i++)
				mem[after.address[i]] = 0;
			/* An address error stacks 14 bytes that the lists may not
			   cover in a test that was skipped. */
			for (i = 0; i < 16; i++)
				m68k_poke8(&cpu, cpu.a[7] + i, 0);
		}
		fclose(f);
		if (verbose || file_failed)
			printf("%-28s %6ld tests, %5ld failed, %5ld address errors, %5ld wrong\n",
				argv[arg], file_total, file_failed, file_skipped, file_wrong);
		total += file_total;
		failed += file_failed;
		skipped += file_skipped;
		wrong += file_wrong;
	}
	printf("%ld tests: %ld passed, %ld failed; not compared: %ld that end in an address "
		"error, %ld known to be wrong\n", total, total - failed - skipped - wrong, failed,
		skipped, wrong);
	free(mem);
	return failed ? 1 : 0;
}
