/* Part of a cut-down version of UNP64, the generic Commodore 64 prg
 * unpacker, with only what is needed to decompress a number of Commodore 64
 * adventure games.
 *
 * (C) 2008-2022 iAN CooG/HVSC Crew^C64Intros
 * Copyright (c) 2002 - 2023 Magnus Lind
 * C++ version based on code adapted to ScummVM by Avijeet Maurya
 *
 * Distributed under the zlib License by kind permission of the original
 * authors Magnus Lind and iAN CooG. The notice is in the file LICENSE in
 * the directory above (terps/unp64), which has to go wherever this file goes.
 */

#include "scanners.h"

namespace Unp64 {

/* MC-Cracken Compressor. The Cup, behind a cracker's intro, is packed with
 * it. Only the common form is here; UNP64 also knows its Crush 3, Cobra,
 * SCC, TSS and crypted variants. */
void scnMCCracken(UnpStr *unp) {
	uint8_t *mem = unp->_mem;
	int p;
	if (unp->_idFlag)
		return;
	if (unp->_depAdr == 0) {
		for (p = 0x810; p < 0x840; p++) {
			if (mem[p] == 0xa9 && mem[p + 2] == 0x85 &&
				u32eq(mem + p + 0x04, 0xAFC600A0) &&
				u32eq(mem + p + 0x2a, 0xFFA2F8D0) &&
				u32eq(mem + p + 0x2e, 0x01004C9A) &&
				u32eq(mem + p + 0x3f, 0x2a2a2a2a) &&
				mem[p + 0x61] == 0x4c) {
				unp->_depAdr = 0x100;
				unp->_endAdr = 0xae;
				unp->_strMem = READ_LE_UINT16(&mem[p + 0x32]);
				unp->_retAdr = READ_LE_UINT16(&mem[p + 0x62]);
				if (unp->_retAdr == 0x1b7 &&
					u32eq(mem + p + 0xed, 0x4CA65920)) {
					unp->_retAdr = 0xa7ae;
					mem[p + 0x62] = 0xae;
					mem[p + 0x63] = 0xa7;
				}
				if (unp->_info->_run == -1) {
					/* start at the first SEI before the depacker */
					unp->_forced = p;
					while (--p >= 0x810)
						if (mem[p] == 0x78)
							unp->_forced = p;
				}
				unp->_idFlag = 1;
				return;
			}
		}
	}
}

} // End of namespace Unp64
