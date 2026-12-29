/* SPDX-License-Identifier: GPL-2.0 */
/* Hynix H27UBG8T2BTR-BC, rev 0.7, section 6.1 (page 56).
 * Pairs: (0,4), (1,5), (2,8), (3,9), ... (250,254), (251,255).
 * Group 0 is the lower page. This differs from Linux's dist3 scheme.
 */
static int h27ubg8t2btr_get_wunit(struct mtd_info *mtd,
			       const struct mtd_pairing_info *info)
{
	int pair = info->pair;
	int page;

	if (mtd->erasesize / mtd->writesize != 256 ||
	    pair < 0 || pair >= 128 || info->group < 0 || info->group > 1)
		return -EINVAL;

	page = pair < 2 ? pair : (pair / 2) * 4 - 2 + (pair & 1);
	if (info->group)
		page += (pair < 2 || pair >= 126) ? 4 : 6;
	return page;
}

static int h27ubg8t2btr_get_info(struct mtd_info *mtd, int page,
			      struct mtd_pairing_info *info)
{
	if (mtd->erasesize / mtd->writesize != 256 || page < 0 || page >= 256)
		return -EINVAL;

	if (page < 4) {
		info->group = 0;
		info->pair = page;
	} else if (page >= 252) {
		info->group = 1;
		info->pair = page - 128;
	} else if (page & 2) {
		info->group = 0;
		info->pair = ((page + 2) / 4) * 2 + (page & 1);
	} else {
		info->group = 1;
		info->pair = (page / 4 - 1) * 2 + (page & 1);
	}
	return 0;
}

static const struct mtd_pairing_scheme h27ubg8t2btr_pairing = {
	.ngroups = 2,
	.get_info = h27ubg8t2btr_get_info,
	.get_wunit = h27ubg8t2btr_get_wunit,
};
