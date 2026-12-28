/* SPDX-License-Identifier: GPL-2.0-or-later
 * Licensed under the GNU General Public License, version 2 or (at your option) any later version: see LICENSE. */

// Loads states over a loop compiled from RAM, in IWRAM and in EWRAM: one that holds the same
// instructions keeps the compiled code, one that holds another instruction drops it.
// usage: statecode

#include "gba.h"
#include "cpu/jit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The two states differ in the loop's first instruction.
static bool check(uint32_t base) {
	struct GBA* gba = gbaCreate();
	size_t const size = gbaStateSize();
	void* first = malloc(size);
	void* second = malloc(size);
	bool ok = false;
	if (!gba || !gba->jit || !first || !second) {
		goto done;
	}

	gbaReset(gba, true);
	uint8_t* const ram = base == 0x03000000 ? gba->iwram : gba->ewram;
	enum { OFFSET = 0x3F8 };
	uint32_t const address = base + OFFSET;
	static const uint8_t loop[] = {
		1, 0, 0xA0, 0xE3, // mov r0, #1
		0xFD, 0xFF, 0xFF, 0xEA, // b back to mov
	};
	memcpy(ram + OFFSET, loop, sizeof(loop));
	gba->cpu.r[15] = address;
	cpuWritePc(gba);
	stepReset(gba);
	gbaSaveState(gba, first);

	ram[OFFSET] = 2;
	gba->cpu.r[15] = address;
	cpuWritePc(gba);
	stepReset(gba);
	gbaSaveState(gba, second);
	gbaRunPart(gba);

	if (gba->cpu.r[0] != 2 || !jitCovers(gba, address)) {
		goto done;
	}
	ram[OFFSET - 4] = 0xFF;
	if (!gbaLoadState(gba, second, size) || ram[OFFSET - 4] || !jitCovers(gba, address)) {
		goto done;
	}
	if (!gbaLoadState(gba, first, size) || jitCovers(gba, address)) {
		goto done;
	}
	gbaRunPart(gba);
	ok = gba->cpu.r[0] == 1 && jitCovers(gba, address);

done:
	free(second);
	free(first);
	if (gba) {
		gbaDestroy(gba);
	}
	return ok;
}

int main(void) {
	bool const iwram = check(0x03000000);
	bool const ewram = check(0x02000000);
	printf("State load and compiled code: IWRAM %s, EWRAM %s\n", iwram ? "PASS" : "FAIL", ewram ? "PASS" : "FAIL");
	return !(iwram && ewram);
}
