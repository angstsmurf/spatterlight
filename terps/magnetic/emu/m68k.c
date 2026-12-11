/*
 * m68k.c -- a Motorola 68000. See m68k.h.
 *
 * Checked against the SingleStepTests 68000 vectors
 * (github.com/SingleStepTests/680x0), which record what the chip does with
 * every opcode: test/m68ktest.c runs them.
 */

#include <setjmp.h>
#include <string.h>

#include "m68k.h"

#define C M68K_C
#define V M68K_V
#define Z M68K_Z
#define N M68K_N
#define X M68K_X

/* Operand sizes, numbered as in most opcodes' size field. */
enum { BYTE, WORD, LONG };

static const uint32_t size_mask[3] = { 0xff, 0xffff, 0xffffffff };
static const uint32_t size_msb[3] = { 0x80, 0x8000, 0x80000000 };
static const int size_bytes[3] = { 1, 2, 4 };

/* ---- Exceptions ---------------------------------------------------- */

static uint32_t read16(struct m68k *cpu, uint32_t address);
static uint32_t read32(struct m68k *cpu, uint32_t address);
static void write16(struct m68k *cpu, uint32_t address, uint32_t value);
static void write32(struct m68k *cpu, uint32_t address, uint32_t value);

void m68k_set_sr(struct m68k *cpu, uint16_t sr)
{
	sr &= 0xa71f;
	if ((sr ^ cpu->sr) & M68K_S)
	{
		uint32_t sp = cpu->a[7];

		cpu->a[7] = cpu->other_sp;
		cpu->other_sp = sp;
	}
	cpu->sr = sr;
}

static void push16(struct m68k *cpu, uint32_t value)
{
	cpu->a[7] -= 2;
	write16(cpu, cpu->a[7], value);
}

static void push32(struct m68k *cpu, uint32_t value)
{
	cpu->a[7] -= 4;
	write32(cpu, cpu->a[7], value);
}

static uint32_t pop16(struct m68k *cpu)
{
	uint32_t value = read16(cpu, cpu->a[7]);

	cpu->a[7] += 2;
	return value;
}

static uint32_t pop32(struct m68k *cpu)
{
	uint32_t value = read32(cpu, cpu->a[7]);

	cpu->a[7] += 4;
	return value;
}

/* Takes an exception: to supervisor mode, the program counter and the old
   status register on the stack, and on from the vector. */
static void exception(struct m68k *cpu, int vector)
{
	uint16_t sr = cpu->sr;

	if (cpu->hook && cpu->hook(cpu, vector))
		return;
	m68k_set_sr(cpu, (uint16_t)((sr | M68K_S) & ~M68K_T));
	push32(cpu, cpu->pc);
	push16(cpu, sr);
	cpu->pc = read32(cpu, (uint32_t)vector * 4);
}

/* An opcode that isn't an instruction, or a privileged one in user mode.
   The program counter stacked is the instruction's own. */
static void illegal(struct m68k *cpu)
{
	int vector = M68K_ILLEGAL;

	if ((cpu->opcode & 0xf000) == 0xa000)
		vector = M68K_LINE_A;
	else if ((cpu->opcode & 0xf000) == 0xf000)
		vector = M68K_LINE_F;
	cpu->pc = cpu->opcode_pc;
	cpu->no_trace = 1;
	exception(cpu, vector);
}

static void privilege(struct m68k *cpu)
{
	cpu->pc = cpu->opcode_pc;
	cpu->no_trace = 1;
	exception(cpu, M68K_PRIVILEGE);
}

/* A bus or address error abandons the instruction where it is. The chip
   stacks more than for other exceptions: the address, the opcode and a
   word saying what kind of access it was. The program counter it stacks is
   somewhere in the instruction; here it is wherever decoding got to. */
static void fault(struct m68k *cpu, int vector, uint32_t address, int write)
{
	cpu->fault_address = address;
	cpu->fault_write = write;
	longjmp(*(jmp_buf *)cpu->abort, vector);
}

static void take_fault(struct m68k *cpu, int vector)
{
	uint16_t sr = cpu->sr;

	cpu->no_trace = 1;
	if (cpu->in_fault)
	{
		/* A second one while stacking the first: the chip gives up. */
		cpu->state = M68K_HALTED;
		return;
	}
	if (cpu->hook && cpu->hook(cpu, vector))
		return;
	cpu->in_fault = 1;
	m68k_set_sr(cpu, (uint16_t)((sr | M68K_S) & ~M68K_T));
	push32(cpu, cpu->pc);
	push16(cpu, sr);
	push16(cpu, cpu->opcode);
	push32(cpu, cpu->fault_address);
	push16(cpu, (uint32_t)((cpu->opcode & 0xffe0) | (cpu->fault_write ? 0 : 0x10) |
		((sr & M68K_S) ? 5 : 1)));
	cpu->pc = read32(cpu, (uint32_t)vector * 4);
	cpu->in_fault = 0;
}

/* ---- Memory -------------------------------------------------------- */

static uint32_t read8(struct m68k *cpu, uint32_t address)
{
	address &= 0xffffff;
	if (address >= cpu->mem_size)
	{
		if (cpu->io)
			return cpu->io(cpu, address, 1, 0, 0) & 0xff;
		if (cpu->empty_reads)
			return 0;
		fault(cpu, M68K_BUS_ERROR, address, 0);
	}
	return cpu->mem[address];
}

static uint32_t read16(struct m68k *cpu, uint32_t address)
{
	const uint8_t *p;

	if (address & 1)
		fault(cpu, M68K_ADDRESS_ERROR, address, 0);
	address &= 0xffffff;
	if (address >= cpu->mem_size || cpu->mem_size - address < 2)
	{
		if (cpu->io)
			return cpu->io(cpu, address, 2, 0, 0) & 0xffff;
		if (cpu->empty_reads)
			return m68k_peek16(cpu, address);
		fault(cpu, M68K_BUS_ERROR, address, 0);
	}
	p = cpu->mem + address;
	return (uint32_t)p[0] << 8 | p[1];
}

static uint32_t read32(struct m68k *cpu, uint32_t address)
{
	const uint8_t *p;

	if (address & 1)
		fault(cpu, M68K_ADDRESS_ERROR, address, 0);
	address &= 0xffffff;
	if (address >= cpu->mem_size || cpu->mem_size - address < 4)
	{
		if (cpu->io)
			return cpu->io(cpu, address, 4, 0, 0) & 0xffffffff;
		if (cpu->empty_reads)
			return m68k_peek32(cpu, address);
		fault(cpu, M68K_BUS_ERROR, address, 0);
	}
	p = cpu->mem + address;
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void write8(struct m68k *cpu, uint32_t address, uint32_t value)
{
	address &= 0xffffff;
	if (address >= cpu->mem_size)
	{
		if (cpu->io)
		{
			cpu->io(cpu, address, 1, value & 0xff, 1);
			return;
		}
		fault(cpu, M68K_BUS_ERROR, address, 1);
	}
	cpu->mem[address] = (uint8_t)value;
}

static void write16(struct m68k *cpu, uint32_t address, uint32_t value)
{
	uint8_t *p;

	if (address & 1)
		fault(cpu, M68K_ADDRESS_ERROR, address, 1);
	address &= 0xffffff;
	if (address >= cpu->mem_size || cpu->mem_size - address < 2)
	{
		if (cpu->io)
		{
			cpu->io(cpu, address, 2, value & 0xffff, 1);
			return;
		}
		fault(cpu, M68K_BUS_ERROR, address, 1);
	}
	p = cpu->mem + address;
	p[0] = (uint8_t)(value >> 8);
	p[1] = (uint8_t)value;
}

static void write32(struct m68k *cpu, uint32_t address, uint32_t value)
{
	uint8_t *p;

	if (address & 1)
		fault(cpu, M68K_ADDRESS_ERROR, address, 1);
	address &= 0xffffff;
	if (address >= cpu->mem_size || cpu->mem_size - address < 4)
	{
		if (cpu->io)
		{
			cpu->io(cpu, address, 4, value & 0xffffffff, 1);
			return;
		}
		fault(cpu, M68K_BUS_ERROR, address, 1);
	}
	p = cpu->mem + address;
	p[0] = (uint8_t)(value >> 24);
	p[1] = (uint8_t)(value >> 16);
	p[2] = (uint8_t)(value >> 8);
	p[3] = (uint8_t)value;
}

static uint32_t read_sized(struct m68k *cpu, uint32_t address, int size)
{
	if (size == BYTE)
		return read8(cpu, address);
	if (size == WORD)
		return read16(cpu, address);
	return read32(cpu, address);
}

static void write_sized(struct m68k *cpu, uint32_t address, int size, uint32_t value)
{
	if (size == BYTE)
		write8(cpu, address, value);
	else if (size == WORD)
		write16(cpu, address, value);
	else
		write32(cpu, address, value);
}

uint32_t m68k_peek8(const struct m68k *cpu, uint32_t address)
{
	address &= 0xffffff;
	return address < cpu->mem_size ? cpu->mem[address] : 0;
}

uint32_t m68k_peek16(const struct m68k *cpu, uint32_t address)
{
	return m68k_peek8(cpu, address) << 8 | m68k_peek8(cpu, address + 1);
}

uint32_t m68k_peek32(const struct m68k *cpu, uint32_t address)
{
	return m68k_peek16(cpu, address) << 16 | m68k_peek16(cpu, address + 2);
}

void m68k_poke8(struct m68k *cpu, uint32_t address, uint32_t value)
{
	address &= 0xffffff;
	if (address < cpu->mem_size)
		cpu->mem[address] = (uint8_t)value;
}

void m68k_poke16(struct m68k *cpu, uint32_t address, uint32_t value)
{
	m68k_poke8(cpu, address, value >> 8);
	m68k_poke8(cpu, address + 1, value);
}

void m68k_poke32(struct m68k *cpu, uint32_t address, uint32_t value)
{
	m68k_poke16(cpu, address, value >> 16);
	m68k_poke16(cpu, address + 2, value);
}

static uint32_t fetch16(struct m68k *cpu)
{
	uint32_t value;

	/* Code is never read from outside memory, whatever empty_reads is. */
	if ((cpu->pc & 0xffffff) >= cpu->mem_size && !(cpu->pc & 1))
		fault(cpu, M68K_BUS_ERROR, cpu->pc & 0xffffff, 0);
	value = read16(cpu, cpu->pc);
	cpu->pc += 2;
	return value;
}

static uint32_t fetch32(struct m68k *cpu)
{
	uint32_t value = fetch16(cpu) << 16;

	return value | fetch16(cpu);
}

static uint32_t sign_extend(uint32_t value, int size)
{
	if (size == BYTE)
		return (uint32_t)(int32_t)(int8_t)value;
	if (size == WORD)
		return (uint32_t)(int32_t)(int16_t)value;
	return value;
}

/* ---- Effective addresses ------------------------------------------- */

/* The addressing modes as bits, to say which an instruction allows. */
#define M_DREG 0x001
#define M_AREG 0x002
#define M_IND 0x004
#define M_POSTINC 0x008
#define M_PREDEC 0x010
#define M_DISP 0x020
#define M_INDEX 0x040
#define M_ABSW 0x080
#define M_ABSL 0x100
#define M_PCDISP 0x200
#define M_PCINDEX 0x400
#define M_IMM 0x800

#define EA_ALL 0xfff
#define EA_DATA 0xffd        /* anything but an address register */
#define EA_DATA_ALT 0x1fd    /* data that can be written */
#define EA_MEM_ALT 0x1fc     /* memory that can be written */
#define EA_ALT 0x1ff         /* anything that can be written */
#define EA_CONTROL 0x7e4     /* modes that give an address without side effects */
#define EA_CONTROL_ALT 0x1e4

static int ea_allowed(int mode, int reg, int allowed)
{
	int bit = mode < 7 ? 1 << mode : reg < 5 ? 0x80 << reg : 0;

	return (bit & allowed) != 0;
}

enum { EA_DREG, EA_AREG, EA_MEMORY, EA_IMMEDIATE };

struct ea
{
	int kind;
	int reg;       /* EA_DREG, EA_AREG */
	uint32_t addr; /* EA_MEMORY: the address; EA_IMMEDIATE: the value */
};

/* The stack pointer stays even when a byte is pushed or popped. */
static uint32_t step_size(int reg, int size)
{
	return (reg == 7 && size == BYTE) ? 2 : (uint32_t)size_bytes[size];
}

static uint32_t indexed(struct m68k *cpu, uint32_t base)
{
	uint32_t ext = fetch16(cpu);
	uint32_t index = (ext & 0x8000) ? cpu->a[(ext >> 12) & 7] : cpu->d[(ext >> 12) & 7];

	if (!(ext & 0x800))
		index = sign_extend(index, WORD);
	return base + index + sign_extend(ext, BYTE);
}

/* Works out an operand, reading the instruction's extension words and
   stepping the address register of a (An)+ or -(An). The mode must be one
   that exists: check with ea_allowed() first. */
static void ea_decode(struct m68k *cpu, int mode, int reg, int size, struct ea *ea)
{
	uint32_t base;

	ea->kind = EA_MEMORY;
	ea->reg = reg;
	ea->addr = 0;
	switch (mode)
	{
	case 0:
		ea->kind = EA_DREG;
		break;
	case 1:
		ea->kind = EA_AREG;
		break;
	case 2:
		ea->addr = cpu->a[reg];
		break;
	case 3:
		ea->addr = cpu->a[reg];
		cpu->a[reg] += step_size(reg, size);
		break;
	case 4:
		cpu->a[reg] -= step_size(reg, size);
		ea->addr = cpu->a[reg];
		break;
	case 5:
		ea->addr = cpu->a[reg] + sign_extend(fetch16(cpu), WORD);
		break;
	case 6:
		ea->addr = indexed(cpu, cpu->a[reg]);
		break;
	default:
		switch (reg)
		{
		case 0:
			ea->addr = sign_extend(fetch16(cpu), WORD);
			break;
		case 1:
			ea->addr = fetch32(cpu);
			break;
		case 2:
			base = cpu->pc;
			ea->addr = base + sign_extend(fetch16(cpu), WORD);
			break;
		case 3:
			base = cpu->pc;
			ea->addr = indexed(cpu, base);
			break;
		default:
			ea->kind = EA_IMMEDIATE;
			if (size == LONG)
				ea->addr = fetch32(cpu);
			else
				ea->addr = fetch16(cpu) & size_mask[size];
			break;
		}
		break;
	}
}

static uint32_t ea_read(struct m68k *cpu, const struct ea *ea, int size)
{
	switch (ea->kind)
	{
	case EA_DREG:
		return cpu->d[ea->reg] & size_mask[size];
	case EA_AREG:
		return cpu->a[ea->reg] & size_mask[size];
	case EA_IMMEDIATE:
		return ea->addr;
	default:
		return read_sized(cpu, ea->addr, size);
	}
}

static void ea_write(struct m68k *cpu, const struct ea *ea, int size, uint32_t value)
{
	uint32_t mask = size_mask[size];

	switch (ea->kind)
	{
	case EA_DREG:
		cpu->d[ea->reg] = (cpu->d[ea->reg] & ~mask) | (value & mask);
		break;
	case EA_AREG:
		cpu->a[ea->reg] = value;
		break;
	case EA_MEMORY:
		write_sized(cpu, ea->addr, size, value);
		break;
	default:
		break;
	}
}

/* ---- Arithmetic and flags ------------------------------------------ */

static void set_flags(struct m68k *cpu, int mask, int flags)
{
	cpu->sr = (uint16_t)((cpu->sr & ~mask) | (flags & mask));
}

/* N and Z from a result; V and C cleared. */
static void logic_flags(struct m68k *cpu, uint32_t result, int size)
{
	int flags = 0;

	if (!(result & size_mask[size]))
		flags |= Z;
	if (result & size_msb[size])
		flags |= N;
	set_flags(cpu, N | Z | V | C, flags);
}

/* dst + src + carry. With extend set this is ADDX, which only ever
   clears Z, so that a chain of them tests a whole long number. */
static uint32_t add(struct m68k *cpu, uint32_t src, uint32_t dst, int carry, int size, int extend)
{
	uint64_t wide = (uint64_t)src + dst + (uint64_t)carry;
	uint32_t result = (uint32_t)wide & size_mask[size];
	int flags = 0;

	if (wide >> (8 * size_bytes[size]) & 1)
		flags |= C | X;
	if ((src ^ result) & (dst ^ result) & size_msb[size])
		flags |= V;
	if (result & size_msb[size])
		flags |= N;
	if (!result && (!extend || (cpu->sr & Z)))
		flags |= Z;
	set_flags(cpu, X | N | Z | V | C, flags);
	return result;
}

/* dst - src - borrow. affected is the flags to change: all but X for a
   compare. */
static uint32_t sub(struct m68k *cpu, uint32_t src, uint32_t dst, int borrow, int size,
	int extend, int affected)
{
	uint64_t wide = (uint64_t)dst - src - (uint64_t)borrow;
	uint32_t result = (uint32_t)wide & size_mask[size];
	int flags = 0;

	if (wide >> (8 * size_bytes[size]) & 1)
		flags |= C | X;
	if ((src ^ dst) & (result ^ dst) & size_msb[size])
		flags |= V;
	if (result & size_msb[size])
		flags |= N;
	if (!result && (!extend || (cpu->sr & Z)))
		flags |= Z;
	set_flags(cpu, affected, flags);
	return result;
}

#define ARITH_FLAGS (X | N | Z | V | C)
#define COMPARE_FLAGS (N | Z | V | C)

/* Binary coded decimal: two digits to a byte. What happens to digits above
   9, and to V, is as the chip does it. */
static uint32_t add_bcd(struct m68k *cpu, uint32_t src, uint32_t dst)
{
	uint32_t x = (cpu->sr & X) ? 1 : 0;
	uint32_t low = (src & 0x0f) + (dst & 0x0f) + x;
	uint32_t sum = (src & 0xf0) + (dst & 0xf0) + low;
	uint32_t binary = sum;
	int flags = cpu->sr & Z;

	if (low > 9)
		sum += 6;
	if ((sum & 0x3f0) > 0x90)
	{
		sum += 0x60;
		flags |= C | X;
	}
	if (sum & 0xff)
		flags &= ~Z;
	if (sum & 0x80)
		flags |= N;
	if (!(binary & 0x80) && (sum & 0x80))
		flags |= V;
	set_flags(cpu, X | N | Z | V | C, flags);
	return sum & 0xff;
}

static uint32_t sub_bcd(struct m68k *cpu, uint32_t src, uint32_t dst)
{
	uint32_t x = (cpu->sr & X) ? 1 : 0;
	uint32_t low = (dst & 0x0f) - (src & 0x0f) - x;
	uint32_t diff = (dst & 0xf0) - (src & 0xf0) + low;
	uint32_t binary = diff;
	uint32_t adjust = 0;
	int flags = cpu->sr & Z;

	if (low & 0xf0)
	{
		diff -= 6;
		adjust = 6;
	}
	if ((dst - src - x) & 0x100)
		diff -= 0x60;
	if ((dst - src - adjust - x) & 0x300)
		flags |= C | X;
	if (diff & 0xff)
		flags &= ~Z;
	if (diff & 0x80)
		flags |= N;
	if ((binary & 0x80) && !(diff & 0x80))
		flags |= V;
	set_flags(cpu, X | N | Z | V | C, flags);
	return diff & 0xff;
}

/* The shifts and rotates. type is 0 arithmetic, 1 logical, 2 rotate
   through X, 3 rotate. */
static uint32_t shift(struct m68k *cpu, int type, int left, uint32_t value, int count, int size)
{
	uint32_t msb = size_msb[size], mask = size_mask[size];
	uint32_t x = (cpu->sr & X) ? 1 : 0, c = 0, bit;
	int overflow = 0, flags = 0, i;

	value &= mask;
	if (type == 2)
		c = x;
	for (i = 0; i < count; i++)
	{
		if (left)
		{
			c = (value & msb) ? 1 : 0;
			value = (value << 1) & mask;
			if (type == 2)
				value |= x;
			else if (type == 3)
				value |= c;
			if (((value & msb) ? 1u : 0u) != c)
				overflow = 1;
		}
		else
		{
			bit = (type == 0) ? (value & msb) : (type == 2) ? (x ? msb : 0) : 0;
			c = value & 1;
			value = (value >> 1) | bit;
			if (type == 3 && c)
				value |= msb;
		}
		if (type != 3)
			x = c;
	}
	if (x)
		flags |= X;
	if (c)
		flags |= C;
	if (type == 0 && overflow)
		flags |= V;
	if (!value)
		flags |= Z;
	if (value & msb)
		flags |= N;
	set_flags(cpu, X | N | Z | V | C, flags);
	return value;
}

static int condition(const struct m68k *cpu, int cc)
{
	int c = (cpu->sr & C) != 0, v = (cpu->sr & V) != 0;
	int z = (cpu->sr & Z) != 0, n = (cpu->sr & N) != 0;

	switch (cc)
	{
	case 0: return 1;
	case 1: return 0;
	case 2: return !c && !z;
	case 3: return c || z;
	case 4: return !c;
	case 5: return c;
	case 6: return !z;
	case 7: return z;
	case 8: return !v;
	case 9: return v;
	case 10: return !n;
	case 11: return n;
	case 12: return n == v;
	case 13: return n != v;
	case 14: return !z && n == v;
	default: return z || n != v;
	}
}

/* ---- Instructions, by the top four bits of the opcode --------------- */

/* BTST, BCHG, BCLR, BSET. A bit of a data register is one of 32, a bit of
   memory one of the 8 of a byte. */
static void bit_op(struct m68k *cpu, int type, uint32_t number, int mode, int reg)
{
	struct ea ea;
	uint32_t value, bit;
	int size = mode == 0 ? LONG : BYTE;

	ea_decode(cpu, mode, reg, BYTE, &ea);
	value = ea_read(cpu, &ea, size);
	bit = (uint32_t)1 << (number & (mode == 0 ? 31 : 7));
	set_flags(cpu, Z, (value & bit) ? 0 : Z);
	if (type == 1)
		value ^= bit;
	else if (type == 2)
		value &= ~bit;
	else if (type == 3)
		value |= bit;
	if (type)
		ea_write(cpu, &ea, size, value);
}

static void line_0(struct m68k *cpu, uint16_t op)
{
	int mode = (op >> 3) & 7, reg = op & 7, size = (op >> 6) & 3;
	int kind = (op >> 9) & 7;
	struct ea ea;
	uint32_t imm, value, result;

	if (op & 0x100)
	{
		if (mode == 1)
		{
			/* MOVEP: every other byte of memory, for 8-bit peripherals. */
			uint32_t address = cpu->a[reg] + sign_extend(fetch16(cpu), WORD);
			int dreg = (op >> 9) & 7, count = (op & 0x40) ? 4 : 2, i;

			if (op & 0x80)
			{
				value = cpu->d[dreg];
				for (i = 0; i < count; i++)
					write8(cpu, address + 2 * (uint32_t)i, value >> (8 * (count - 1 - i)));
			}
			else
			{
				value = 0;
				for (i = 0; i < count; i++)
					value = value << 8 | read8(cpu, address + 2 * (uint32_t)i);
				if (count == 4)
					cpu->d[dreg] = value;
				else
					cpu->d[dreg] = (cpu->d[dreg] & 0xffff0000) | value;
			}
			return;
		}
		if (!ea_allowed(mode, reg, size == 0 ? EA_DATA : EA_DATA_ALT))
		{
			illegal(cpu);
			return;
		}
		bit_op(cpu, size, cpu->d[kind], mode, reg);
		return;
	}

	if (kind == 4)
	{
		if (!ea_allowed(mode, reg, size == 0 ? EA_DATA & ~M_IMM : EA_DATA_ALT))
		{
			illegal(cpu);
			return;
		}
		imm = fetch16(cpu);
		bit_op(cpu, size, imm, mode, reg);
		return;
	}

	if (kind == 7 || size == 3)
	{
		illegal(cpu);
		return;
	}

	if (mode == 7 && reg == 4 && (kind == 0 || kind == 1 || kind == 5) && size != LONG)
	{
		/* ORI, ANDI, EORI to the condition codes or the status register. */
		if (size == WORD && !(cpu->sr & M68K_S))
		{
			privilege(cpu);
			return;
		}
		imm = fetch16(cpu);
		value = cpu->sr;
		if (size == BYTE)
			imm &= 0xff;
		if (kind == 0)
			result = value | imm;
		else if (kind == 1)
			result = value & (imm | (size == BYTE ? 0xff00 : 0));
		else
			result = value ^ imm;
		m68k_set_sr(cpu, (uint16_t)result);
		return;
	}

	if (!ea_allowed(mode, reg, EA_DATA_ALT))
	{
		illegal(cpu);
		return;
	}
	imm = size == LONG ? fetch32(cpu) : fetch16(cpu) & size_mask[size];
	ea_decode(cpu, mode, reg, size, &ea);
	value = ea_read(cpu, &ea, size);
	switch (kind)
	{
	case 0: /* ORI */
		result = value | imm;
		logic_flags(cpu, result, size);
		break;
	case 1: /* ANDI */
		result = value & imm;
		logic_flags(cpu, result, size);
		break;
	case 2: /* SUBI */
		result = sub(cpu, imm, value, 0, size, 0, ARITH_FLAGS);
		break;
	case 3: /* ADDI */
		result = add(cpu, imm, value, 0, size, 0);
		break;
	case 5: /* EORI */
		result = value ^ imm;
		logic_flags(cpu, result, size);
		break;
	default: /* CMPI */
		sub(cpu, imm, value, 0, size, 0, COMPARE_FLAGS);
		return;
	}
	ea_write(cpu, &ea, size, result);
}

/* MOVE and MOVEA. */
static void line_move(struct m68k *cpu, uint16_t op, int size)
{
	int src_mode = (op >> 3) & 7, src_reg = op & 7;
	int dst_mode = (op >> 6) & 7, dst_reg = (op >> 9) & 7;
	struct ea src, dst;
	uint32_t value;

	if (!ea_allowed(src_mode, src_reg, size == BYTE ? EA_DATA : EA_ALL) ||
		!ea_allowed(dst_mode, dst_reg, size == BYTE ? EA_DATA_ALT : EA_ALT))
	{
		illegal(cpu);
		return;
	}
	ea_decode(cpu, src_mode, src_reg, size, &src);
	value = ea_read(cpu, &src, size);
	if (dst_mode == 1)
	{
		cpu->a[dst_reg] = sign_extend(value, size);
		return;
	}
	ea_decode(cpu, dst_mode, dst_reg, size, &dst);
	ea_write(cpu, &dst, size, value);
	logic_flags(cpu, value, size);
}

static void movem(struct m68k *cpu, uint16_t op)
{
	int mode = (op >> 3) & 7, reg = op & 7;
	int size = (op & 0x40) ? LONG : WORD, to_regs = (op & 0x400) != 0;
	uint32_t bytes = (uint32_t)size_bytes[size], list, address, value;
	struct ea ea;
	int i;

	if (!ea_allowed(mode, reg, to_regs ? EA_CONTROL | M_POSTINC : EA_CONTROL_ALT | M_PREDEC))
	{
		illegal(cpu);
		return;
	}
	list = fetch16(cpu);
	if (mode == 4)
	{
		/* To -(An): the list is the other way round, and the registers go
		   down from A7. An itself is stored as it was before. */
		address = cpu->a[reg];
		for (i = 0; i < 16; i++)
		{
			if (!(list & (1u << i)))
				continue;
			address -= bytes;
			value = (15 - i) < 8 ? cpu->d[15 - i] : cpu->a[15 - i - 8];
			write_sized(cpu, address, size, value);
		}
		cpu->a[reg] = address;
		return;
	}
	if (mode == 3)
		address = cpu->a[reg];
	else
	{
		ea_decode(cpu, mode, reg, size, &ea);
		address = ea.addr;
	}
	for (i = 0; i < 16; i++)
	{
		if (!(list & (1u << i)))
			continue;
		if (to_regs)
		{
			value = sign_extend(read_sized(cpu, address, size), size);
			if (i < 8)
				cpu->d[i] = value;
			else
				cpu->a[i - 8] = value;
		}
		else
			write_sized(cpu, address, size, i < 8 ? cpu->d[i] : cpu->a[i - 8]);
		address += bytes;
	}
	if (mode == 3)
		cpu->a[reg] = address;
}

/* LEA and CHK (line 4 with bit 8 set).  Returns 0 for an illegal
   instruction. */
static int line_4_lea_chk(struct m68k *cpu, uint16_t op)
{
	int mode = (op >> 3) & 7, reg = op & 7, size = (op >> 6) & 3;
	int dreg = (op >> 9) & 7;
	struct ea ea;

	if (size == 3)
	{
		/* LEA */
		if (!ea_allowed(mode, reg, EA_CONTROL))
			return 0;
		ea_decode(cpu, mode, reg, LONG, &ea);
		cpu->a[dreg] = ea.addr;
		return 1;
	}
	if (size == 2)
	{
		/* CHK: trap if a register is below 0 or above a limit. */
		int16_t bound, number;
		int flags;

		if (!ea_allowed(mode, reg, EA_DATA))
			return 0;
		ea_decode(cpu, mode, reg, WORD, &ea);
		bound = (int16_t)ea_read(cpu, &ea, WORD);
		number = (int16_t)cpu->d[dreg];
		/* N is only changed when it traps. */
		flags = cpu->sr & N;
		if (number < 0)
			flags = N;
		else if (number > bound)
			flags = 0;
		set_flags(cpu, N | Z | V | C, flags);
		if (number < 0 || number > bound)
			exception(cpu, M68K_CHK);
		return 1;
	}
	return 0;
}

/* NBCD, SWAP, PEA, EXT and MOVEM to memory (0x48xx).  Returns 0 for an
   illegal instruction. */
static int line_4_group_48(struct m68k *cpu, uint16_t op)
{
	int mode = (op >> 3) & 7, reg = op & 7, size = (op >> 6) & 3;
	struct ea ea;
	uint32_t value, result;

	if (size == 0)
	{
		/* NBCD */
		if (!ea_allowed(mode, reg, EA_DATA_ALT))
			return 0;
		ea_decode(cpu, mode, reg, BYTE, &ea);
		result = sub_bcd(cpu, ea_read(cpu, &ea, BYTE), 0);
		ea_write(cpu, &ea, BYTE, result);
		return 1;
	}
	if (size == 1)
	{
		if (mode == 0)
		{
			/* SWAP */
			cpu->d[reg] = cpu->d[reg] << 16 | cpu->d[reg] >> 16;
			logic_flags(cpu, cpu->d[reg], LONG);
			return 1;
		}
		/* PEA */
		if (!ea_allowed(mode, reg, EA_CONTROL))
			return 0;
		ea_decode(cpu, mode, reg, LONG, &ea);
		push32(cpu, ea.addr);
		return 1;
	}
	if (mode == 0)
	{
		/* EXT */
		if (size == 2)
		{
			value = sign_extend(cpu->d[reg], BYTE);
			cpu->d[reg] = (cpu->d[reg] & 0xffff0000) | (value & 0xffff);
			logic_flags(cpu, value, WORD);
		}
		else
		{
			cpu->d[reg] = sign_extend(cpu->d[reg], WORD);
			logic_flags(cpu, cpu->d[reg], LONG);
		}
		return 1;
	}
	movem(cpu, op);
	return 1;
}

/* The control group, 0x4E4x-0x4E7x: TRAP, LINK, UNLK, MOVE USP, RESET,
   NOP, STOP, RTE, RTS, TRAPV and RTR.  Returns 0 for an illegal
   instruction. */
static int line_4_control(struct m68k *cpu, uint16_t op)
{
	int mode = (op >> 3) & 7, reg = op & 7;
	uint32_t value;

	switch (mode)
	{
	case 0:
	case 1:
		exception(cpu, M68K_TRAP + (op & 15));
		return 1;
	case 2: /* LINK */
		value = sign_extend(fetch16(cpu), WORD);
		cpu->a[7] -= 4;
		write32(cpu, cpu->a[7], cpu->a[reg]);
		cpu->a[reg] = cpu->a[7];
		cpu->a[7] += value;
		return 1;
	case 3: /* UNLK */
		cpu->a[7] = cpu->a[reg];
		value = read32(cpu, cpu->a[7]);
		cpu->a[7] += 4;
		cpu->a[reg] = value;
		return 1;
	case 4: /* MOVE An,USP */
	case 5: /* MOVE USP,An */
		if (!(cpu->sr & M68K_S))
			privilege(cpu);
		else if (mode == 4)
			cpu->other_sp = cpu->a[reg];
		else
			cpu->a[reg] = cpu->other_sp;
		return 1;
	case 6:
		break;
	default:
		return 0;
	}

	switch (reg)
	{
	case 0: /* RESET: a signal to the hardware around the chip */
		if (!(cpu->sr & M68K_S))
			privilege(cpu);
		return 1;
	case 1: /* NOP */
		return 1;
	case 2: /* STOP: wait for an interrupt, and there are none */
		if (!(cpu->sr & M68K_S))
		{
			privilege(cpu);
			return 1;
		}
		m68k_set_sr(cpu, (uint16_t)fetch16(cpu));
		cpu->state = M68K_STOPPED;
		return 1;
	case 3: /* RTE */
		if (!(cpu->sr & M68K_S))
		{
			privilege(cpu);
			return 1;
		}
		value = pop16(cpu);
		cpu->pc = pop32(cpu);
		m68k_set_sr(cpu, (uint16_t)value);
		return 1;
	case 5: /* RTS */
		cpu->pc = pop32(cpu);
		return 1;
	case 6: /* TRAPV */
		if (cpu->sr & V)
			exception(cpu, M68K_TRAPV);
		return 1;
	case 7: /* RTR */
		value = pop16(cpu);
		cpu->pc = pop32(cpu);
		m68k_set_sr(cpu, (uint16_t)((cpu->sr & 0xff00) | (value & 0xff)));
		return 1;
	default:
		return 0;
	}
}

static void line_4(struct m68k *cpu, uint16_t op)
{
	int mode = (op >> 3) & 7, reg = op & 7, size = (op >> 6) & 3;
	int dreg = (op >> 9) & 7;
	struct ea ea;
	uint32_t value, result;

	if (op & 0x100)
	{
		if (!line_4_lea_chk(cpu, op))
			illegal(cpu);
		return;
	}

	switch (dreg)
	{
	case 0:
		if (!ea_allowed(mode, reg, EA_DATA_ALT))
			break;
		if (size == 3)
		{
			/* MOVE from SR */
			ea_decode(cpu, mode, reg, WORD, &ea);
			ea_write(cpu, &ea, WORD, cpu->sr);
			return;
		}
		/* NEGX */
		ea_decode(cpu, mode, reg, size, &ea);
		value = ea_read(cpu, &ea, size);
		result = sub(cpu, value, 0, (cpu->sr & X) ? 1 : 0, size, 1, ARITH_FLAGS);
		ea_write(cpu, &ea, size, result);
		return;
	case 1:
		if (size == 3 || !ea_allowed(mode, reg, EA_DATA_ALT))
			break;
		/* CLR */
		ea_decode(cpu, mode, reg, size, &ea);
		ea_write(cpu, &ea, size, 0);
		logic_flags(cpu, 0, size);
		return;
	case 2:
		if (size == 3)
		{
			/* MOVE to CCR */
			if (!ea_allowed(mode, reg, EA_DATA))
				break;
			ea_decode(cpu, mode, reg, WORD, &ea);
			value = ea_read(cpu, &ea, WORD);
			m68k_set_sr(cpu, (uint16_t)((cpu->sr & 0xff00) | (value & 0xff)));
			return;
		}
		if (!ea_allowed(mode, reg, EA_DATA_ALT))
			break;
		/* NEG */
		ea_decode(cpu, mode, reg, size, &ea);
		value = ea_read(cpu, &ea, size);
		result = sub(cpu, value, 0, 0, size, 0, ARITH_FLAGS);
		ea_write(cpu, &ea, size, result);
		return;
	case 3:
		if (size == 3)
		{
			/* MOVE to SR */
			if (!ea_allowed(mode, reg, EA_DATA))
				break;
			if (!(cpu->sr & M68K_S))
			{
				privilege(cpu);
				return;
			}
			ea_decode(cpu, mode, reg, WORD, &ea);
			m68k_set_sr(cpu, (uint16_t)ea_read(cpu, &ea, WORD));
			return;
		}
		if (!ea_allowed(mode, reg, EA_DATA_ALT))
			break;
		/* NOT */
		ea_decode(cpu, mode, reg, size, &ea);
		result = ~ea_read(cpu, &ea, size) & size_mask[size];
		ea_write(cpu, &ea, size, result);
		logic_flags(cpu, result, size);
		return;
	case 4:
		if (line_4_group_48(cpu, op))
			return;
		break;
	case 5:
		if (!ea_allowed(mode, reg, EA_DATA_ALT))
			break;
		if (size == 3)
		{
			/* TAS: test a byte and set its top bit. */
			ea_decode(cpu, mode, reg, BYTE, &ea);
			value = ea_read(cpu, &ea, BYTE);
			logic_flags(cpu, value, BYTE);
			ea_write(cpu, &ea, BYTE, value | 0x80);
			return;
		}
		/* TST */
		ea_decode(cpu, mode, reg, size, &ea);
		logic_flags(cpu, ea_read(cpu, &ea, size), size);
		return;
	case 6:
		if (size < 2)
			break;
		movem(cpu, op);
		return;
	default:
		if (size == 2 || size == 3)
		{
			/* JSR, JMP */
			if (!ea_allowed(mode, reg, EA_CONTROL))
				break;
			ea_decode(cpu, mode, reg, LONG, &ea);
			if (size == 2)
				push32(cpu, cpu->pc);
			cpu->pc = ea.addr;
			return;
		}
		if (size == 1 && line_4_control(cpu, op))
			return;
		break;
	}
	illegal(cpu);
}

/* ADDQ, SUBQ, Scc, DBcc. */
static void line_5(struct m68k *cpu, uint16_t op)
{
	int mode = (op >> 3) & 7, reg = op & 7, size = (op >> 6) & 3;
	struct ea ea;
	uint32_t value, data;

	if (size == 3)
	{
		int cc = (op >> 8) & 15;

		if (mode == 1)
		{
			/* DBcc: unless the condition holds, count a register down
			   and branch until it passes 0. */
			uint32_t base = cpu->pc;
			uint32_t disp = sign_extend(fetch16(cpu), WORD);

			if (!condition(cpu, cc))
			{
				value = (cpu->d[reg] - 1) & 0xffff;
				cpu->d[reg] = (cpu->d[reg] & 0xffff0000) | value;
				if (value != 0xffff)
					cpu->pc = base + disp;
			}
			return;
		}
		if (!ea_allowed(mode, reg, EA_DATA_ALT))
		{
			illegal(cpu);
			return;
		}
		ea_decode(cpu, mode, reg, BYTE, &ea);
		ea_write(cpu, &ea, BYTE, condition(cpu, cc) ? 0xff : 0);
		return;
	}

	if (!ea_allowed(mode, reg, size == BYTE ? EA_DATA_ALT : EA_ALT))
	{
		illegal(cpu);
		return;
	}
	data = (op >> 9) & 7;
	if (!data)
		data = 8;
	if (mode == 1)
	{
		/* To an address register: the whole register, and no flags. */
		if (op & 0x100)
			cpu->a[reg] -= data;
		else
			cpu->a[reg] += data;
		return;
	}
	ea_decode(cpu, mode, reg, size, &ea);
	value = ea_read(cpu, &ea, size);
	if (op & 0x100)
		value = sub(cpu, data, value, 0, size, 0, ARITH_FLAGS);
	else
		value = add(cpu, data, value, 0, size, 0);
	ea_write(cpu, &ea, size, value);
}

/* BRA, BSR, Bcc. */
static void line_6(struct m68k *cpu, uint16_t op)
{
	int cc = (op >> 8) & 15;
	uint32_t base = cpu->pc;
	uint32_t disp = sign_extend(op, BYTE);

	if (!disp)
		disp = sign_extend(fetch16(cpu), WORD);
	if (cc == 1)
		push32(cpu, cpu->pc);
	else if (!condition(cpu, cc))
		return;
	cpu->pc = base + disp;
}

/* DIVU and DIVS: 32 bits by 16, giving a 16-bit quotient and remainder.
   A quotient that doesn't fit leaves the register alone and sets V. */
static void divide(struct m68k *cpu, uint16_t op, int is_signed)
{
	int mode = (op >> 3) & 7, reg = op & 7, dreg = (op >> 9) & 7;
	struct ea ea;
	uint32_t divisor, dividend = cpu->d[dreg];
	int flags = 0, overflow = V | (cpu->sr & (N | Z));

	if (!ea_allowed(mode, reg, EA_DATA))
	{
		illegal(cpu);
		return;
	}
	ea_decode(cpu, mode, reg, WORD, &ea);
	divisor = ea_read(cpu, &ea, WORD);
	if (!divisor)
	{
		set_flags(cpu, N | Z | V | C, 0);
		exception(cpu, M68K_DIVIDE_BY_ZERO);
		return;
	}
	if (is_signed)
	{
		int64_t num = (int32_t)dividend, den = (int16_t)divisor;
		int64_t quotient = num / den, remainder = num % den;

		if (quotient > 32767 || quotient < -32768)
			flags = overflow;
		else
		{
			cpu->d[dreg] = ((uint32_t)remainder & 0xffff) << 16 | ((uint32_t)quotient & 0xffff);
			if (!quotient)
				flags |= Z;
			if (quotient < 0)
				flags |= N;
		}
	}
	else
	{
		uint32_t quotient = dividend / divisor, remainder = dividend % divisor;

		if (quotient > 0xffff)
			flags = overflow;
		else
		{
			cpu->d[dreg] = remainder << 16 | quotient;
			if (!quotient)
				flags |= Z;
			if (quotient & 0x8000)
				flags |= N;
		}
	}
	set_flags(cpu, N | Z | V | C, flags);
}

static void multiply(struct m68k *cpu, uint16_t op, int is_signed)
{
	int mode = (op >> 3) & 7, reg = op & 7, dreg = (op >> 9) & 7;
	struct ea ea;
	uint32_t src, result;

	if (!ea_allowed(mode, reg, EA_DATA))
	{
		illegal(cpu);
		return;
	}
	ea_decode(cpu, mode, reg, WORD, &ea);
	src = ea_read(cpu, &ea, WORD);
	if (is_signed)
		result = (uint32_t)((int32_t)(int16_t)src * (int32_t)(int16_t)cpu->d[dreg]);
	else
		result = src * (cpu->d[dreg] & 0xffff);
	cpu->d[dreg] = result;
	logic_flags(cpu, result, LONG);
}

/* ABCD, SBCD, ADDX and SUBX, which all work on two data registers or on
   two memory operands addressed with -(An). */
enum { OP_ABCD, OP_SBCD, OP_ADDX, OP_SUBX };

static void extended(struct m68k *cpu, uint16_t op, int what, int size)
{
	int src_reg = op & 7, dst_reg = (op >> 9) & 7, mode = (op & 8) ? 4 : 0;
	struct ea src, dst;
	uint32_t s, d, result;
	int x = (cpu->sr & X) ? 1 : 0;

	ea_decode(cpu, mode, src_reg, size, &src);
	s = ea_read(cpu, &src, size);
	ea_decode(cpu, mode, dst_reg, size, &dst);
	d = ea_read(cpu, &dst, size);
	switch (what)
	{
	case OP_ABCD:
		result = add_bcd(cpu, s, d);
		break;
	case OP_SBCD:
		result = sub_bcd(cpu, s, d);
		break;
	case OP_ADDX:
		result = add(cpu, s, d, x, size, 1);
		break;
	default:
		result = sub(cpu, s, d, x, size, 1, ARITH_FLAGS);
		break;
	}
	ea_write(cpu, &dst, size, result);
}

/* The instructions that share a layout: OR, SUB, CMP/EOR, AND and ADD
   between a data register and an operand, in either direction, and the
   address register forms SUBA, CMPA and ADDA. */
enum { OP_OR, OP_SUB, OP_CMP_EOR, OP_AND, OP_ADD };

static void two_operand(struct m68k *cpu, uint16_t op, int what)
{
	int mode = (op >> 3) & 7, reg = op & 7, dreg = (op >> 9) & 7;
	int opmode = (op >> 6) & 7, size = opmode & 3;
	int arithmetic = what == OP_SUB || what == OP_CMP_EOR || what == OP_ADD;
	struct ea ea;
	uint32_t src, dst, result;

	if (size == 3)
	{
		/* SUBA, CMPA, ADDA: a word operand is sign extended and the
		   whole address register takes part. */
		size = (opmode & 4) ? LONG : WORD;
		if (!ea_allowed(mode, reg, EA_ALL))
		{
			illegal(cpu);
			return;
		}
		ea_decode(cpu, mode, reg, size, &ea);
		src = sign_extend(ea_read(cpu, &ea, size), size);
		if (what == OP_SUB)
			cpu->a[dreg] -= src;
		else if (what == OP_ADD)
			cpu->a[dreg] += src;
		else
			sub(cpu, src, cpu->a[dreg], 0, LONG, 0, COMPARE_FLAGS);
		return;
	}

	if (!(opmode & 4))
	{
		/* <ea>,Dn */
		if (!ea_allowed(mode, reg, (arithmetic && size != BYTE) ? EA_ALL : EA_DATA))
		{
			illegal(cpu);
			return;
		}
		ea_decode(cpu, mode, reg, size, &ea);
		src = ea_read(cpu, &ea, size);
		dst = cpu->d[dreg] & size_mask[size];
		switch (what)
		{
		case OP_OR:
			result = dst | src;
			logic_flags(cpu, result, size);
			break;
		case OP_AND:
			result = dst & src;
			logic_flags(cpu, result, size);
			break;
		case OP_SUB:
			result = sub(cpu, src, dst, 0, size, 0, ARITH_FLAGS);
			break;
		case OP_ADD:
			result = add(cpu, src, dst, 0, size, 0);
			break;
		default: /* CMP */
			sub(cpu, src, dst, 0, size, 0, COMPARE_FLAGS);
			return;
		}
		cpu->d[dreg] = (cpu->d[dreg] & ~size_mask[size]) | result;
		return;
	}

	/* Dn,<ea> */
	if (what == OP_CMP_EOR)
	{
		if (mode == 1)
		{
			/* CMPM (Ay)+,(Ax)+ */
			struct ea other;

			ea_decode(cpu, 3, reg, size, &ea);
			src = ea_read(cpu, &ea, size);
			ea_decode(cpu, 3, dreg, size, &other);
			dst = ea_read(cpu, &other, size);
			sub(cpu, src, dst, 0, size, 0, COMPARE_FLAGS);
			return;
		}
		if (!ea_allowed(mode, reg, EA_DATA_ALT))
		{
			illegal(cpu);
			return;
		}
	}
	else if (!ea_allowed(mode, reg, EA_MEM_ALT))
	{
		illegal(cpu);
		return;
	}
	ea_decode(cpu, mode, reg, size, &ea);
	dst = ea_read(cpu, &ea, size);
	src = cpu->d[dreg] & size_mask[size];
	switch (what)
	{
	case OP_OR:
		result = dst | src;
		logic_flags(cpu, result, size);
		break;
	case OP_AND:
		result = dst & src;
		logic_flags(cpu, result, size);
		break;
	case OP_SUB:
		result = sub(cpu, src, dst, 0, size, 0, ARITH_FLAGS);
		break;
	case OP_ADD:
		result = add(cpu, src, dst, 0, size, 0);
		break;
	default: /* EOR */
		result = dst ^ src;
		logic_flags(cpu, result, size);
		break;
	}
	ea_write(cpu, &ea, size, result);
}

static void line_8(struct m68k *cpu, uint16_t op)
{
	int opmode = (op >> 6) & 7, mode = (op >> 3) & 7;

	if (opmode == 3)
		divide(cpu, op, 0);
	else if (opmode == 7)
		divide(cpu, op, 1);
	else if (opmode == 4 && mode < 2)
		extended(cpu, op, OP_SBCD, BYTE);
	else
		two_operand(cpu, op, OP_OR);
}

static void line_9_d(struct m68k *cpu, uint16_t op, int is_add)
{
	int opmode = (op >> 6) & 7, mode = (op >> 3) & 7;

	if (opmode >= 4 && opmode <= 6 && mode < 2)
		extended(cpu, op, is_add ? OP_ADDX : OP_SUBX, opmode & 3);
	else
		two_operand(cpu, op, is_add ? OP_ADD : OP_SUB);
}

static void line_c(struct m68k *cpu, uint16_t op)
{
	int opmode = (op >> 6) & 7, mode = (op >> 3) & 7;
	int rx = (op >> 9) & 7, ry = op & 7;
	uint32_t value;

	if (opmode == 3)
		multiply(cpu, op, 0);
	else if (opmode == 7)
		multiply(cpu, op, 1);
	else if (opmode == 4 && mode < 2)
		extended(cpu, op, OP_ABCD, BYTE);
	else if (opmode == 5 && mode == 0)
	{
		/* EXG Dx,Dy */
		value = cpu->d[rx];
		cpu->d[rx] = cpu->d[ry];
		cpu->d[ry] = value;
	}
	else if (opmode == 5 && mode == 1)
	{
		/* EXG Ax,Ay */
		value = cpu->a[rx];
		cpu->a[rx] = cpu->a[ry];
		cpu->a[ry] = value;
	}
	else if (opmode == 6 && mode == 1)
	{
		/* EXG Dx,Ay */
		value = cpu->d[rx];
		cpu->d[rx] = cpu->a[ry];
		cpu->a[ry] = value;
	}
	else
		two_operand(cpu, op, OP_AND);
}

/* Shifts and rotates: of a data register by a count, or of a word of
   memory by one. */
static void line_e(struct m68k *cpu, uint16_t op)
{
	int mode = (op >> 3) & 7, reg = op & 7, size = (op >> 6) & 3;
	int left = (op & 0x100) != 0;
	struct ea ea;
	int count;

	if (size == 3)
	{
		if ((op & 0x800) || !ea_allowed(mode, reg, EA_MEM_ALT))
		{
			illegal(cpu);
			return;
		}
		ea_decode(cpu, mode, reg, WORD, &ea);
		ea_write(cpu, &ea, WORD,
			shift(cpu, (op >> 9) & 3, left, ea_read(cpu, &ea, WORD), 1, WORD));
		return;
	}
	count = (op >> 9) & 7;
	if (op & 0x20)
		count = (int)(cpu->d[count] & 63);
	else if (!count)
		count = 8;
	cpu->d[reg] = (cpu->d[reg] & ~size_mask[size]) |
		shift(cpu, (op >> 3) & 3, left, cpu->d[reg], count, size);
}

static void step(struct m68k *cpu)
{
	uint16_t op;
	int traced = (cpu->sr & M68K_T) != 0;

	cpu->no_trace = 0;
	cpu->opcode_pc = cpu->pc;
	op = (uint16_t)fetch16(cpu);
	cpu->opcode = op;
	switch (op >> 12)
	{
	case 0x0:
		line_0(cpu, op);
		break;
	case 0x1:
		line_move(cpu, op, BYTE);
		break;
	case 0x2:
		line_move(cpu, op, LONG);
		break;
	case 0x3:
		line_move(cpu, op, WORD);
		break;
	case 0x4:
		line_4(cpu, op);
		break;
	case 0x5:
		line_5(cpu, op);
		break;
	case 0x6:
		line_6(cpu, op);
		break;
	case 0x7:
		if (op & 0x100)
			illegal(cpu);
		else
		{
			/* MOVEQ */
			cpu->d[(op >> 9) & 7] = sign_extend(op, BYTE);
			logic_flags(cpu, cpu->d[(op >> 9) & 7], LONG);
		}
		break;
	case 0x8:
		line_8(cpu, op);
		break;
	case 0x9:
		line_9_d(cpu, op, 0);
		break;
	case 0xb:
		two_operand(cpu, op, OP_CMP_EOR);
		break;
	case 0xc:
		line_c(cpu, op);
		break;
	case 0xd:
		line_9_d(cpu, op, 1);
		break;
	case 0xe:
		line_e(cpu, op);
		break;
	default: /* 0xa and 0xf: not instructions */
		illegal(cpu);
		break;
	}
	/* The chip has fetched the next opcode by now. */
	if (cpu->pc & 1)
		fault(cpu, M68K_ADDRESS_ERROR, cpu->pc, 0);
	if (traced && !cpu->no_trace)
		exception(cpu, M68K_TRACE);
}

void m68k_init(struct m68k *cpu, uint8_t *mem, uint32_t mem_size)
{
	memset(cpu, 0, sizeof(*cpu));
	cpu->mem = mem;
	cpu->mem_size = mem_size;
	cpu->sr = M68K_S | 0x0700;
	cpu->state = M68K_RUNNING;
}

void m68k_stop(struct m68k *cpu)
{
	if (cpu->state == M68K_RUNNING)
		cpu->state = M68K_STOPPED;
}

int m68k_run(struct m68k *cpu, long count)
{
	jmp_buf env;
	void *outer = cpu->abort;
	volatile long left = count;
	int vector;

	cpu->abort = &env;
	vector = setjmp(env);
	if (vector)
		take_fault(cpu, vector);
	while (cpu->state == M68K_RUNNING && left > 0)
	{
		left--;
		step(cpu);
		if (cpu->after)
			cpu->after(cpu);
	}
	cpu->abort = outer;
	return cpu->state;
}
