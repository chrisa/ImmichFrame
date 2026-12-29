/* Exercise the exact mapping used by the kernel module against the datasheet. */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
struct mtd_info { unsigned int erasesize, writesize; };
struct mtd_pairing_info { int pair, group; };
struct mtd_pairing_scheme {
	int ngroups;
	int (*get_info)(struct mtd_info *, int, struct mtd_pairing_info *);
	int (*get_wunit)(struct mtd_info *, const struct mtd_pairing_info *);
};
#include "h27ubg8t2btr.h"

int main(void)
{
	struct mtd_info mtd = { 2097152, 8192 };
	int seen[256] = { 0 }, pair = 0;
	int row, column, group;

	/* Each datasheet row lists two adjacent pairs. The first and last
	 * row have distance 4; the other rows have distance 6.
	 */
	for (row = 0; row < 64; row++) {
		for (column = 0; column < 2; column++, pair++) {
			int lower = row ? row * 4 - 2 + column : column;
			int upper = row == 63 ? 254 + column : row * 4 + 4 + column;
			for (group = 0; group < 2; group++) {
				struct mtd_pairing_info in = { pair, group }, out;
				int expected = group ? upper : lower;
				int page = h27ubg8t2btr_pairing.get_wunit(&mtd, &in);
				assert(page == expected);
				assert(!seen[page]++);
				assert(!h27ubg8t2btr_pairing.get_info(&mtd, page, &out));
				assert(out.pair == pair && out.group == group);
			}
		}
	}
	assert(pair == 128);
	for (row = 0; row < 256; row++)
		assert(seen[row] == 1);
	puts("All 128 datasheet pairs and 256 reverse mappings pass");
	return 0;
}
