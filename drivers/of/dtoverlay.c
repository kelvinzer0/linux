// SPDX-License-Identifier: GPL-2.0
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/string.h>

#include "dtoverlay/libfdt.h"

#include "dtoverlay.h"

#define DTOVERLAY_MAX 16

static char dtoverlay_list[256] __initdata;

static int __init dtoverlay_setup(char *s)
{
	if (s)
		snprintf(dtoverlay_list, sizeof(dtoverlay_list), "%s", s);
	return 0;
}
early_param("dtoverlay", dtoverlay_setup);

static const struct dtoverlay_blob * __init dtoverlay_find(const char *name,
							   int len)
{
	const struct dtoverlay_blob *b;

	for (b = dtoverlay_blobs; b->name; b++)
		if (strlen(b->name) == len && !strncmp(b->name, name, len))
			return b;
	return NULL;
}

void * __init of_dtoverlay_apply(void *fdt, void *(*alloc)(u64 size, u64 align))
{
	const struct dtoverlay_blob *sel[DTOVERLAY_MAX];
	const char *p = dtoverlay_list;
	unsigned int size, largest = 0;
	int n = 0, i, len, err;
	void *buf, *ovl;

	if (!fdt || !dtoverlay_list[0])
		return fdt;

	if (fdt_check_header(fdt)) {
		pr_err("dtoverlay: the boot device tree is not valid\n");
		return fdt;
	}
	size = fdt_totalsize(fdt);

	while (*p) {
		len = strcspn(p, ",");
		if (len) {
			if (n == DTOVERLAY_MAX) {
				pr_err("dtoverlay: more than %d overlays, none applied\n",
				       DTOVERLAY_MAX);
				return fdt;
			}
			sel[n] = dtoverlay_find(p, len);
			if (!sel[n]) {
				pr_err("dtoverlay: no overlay '%.*s' in this kernel, none applied\n",
				       len, p);
				return fdt;
			}
			size += 2 * sel[n]->size;
			largest = max(largest, sel[n]->size);
			n++;
		}
		p += len;
		if (*p)
			p++;
	}
	if (!n)
		return fdt;

	size += 4096;
	buf = alloc(size, 8);
	ovl = alloc(largest, 8);
	if (!buf || !ovl) {
		pr_err("dtoverlay: out of memory, none applied\n");
		return fdt;
	}

	err = fdt_open_into(fdt, buf, size);
	for (i = 0; !err && i < n; i++) {
		memcpy(ovl, sel[i]->data, sel[i]->size);
		err = fdt_overlay_apply(buf, ovl);
	}
	if (!err)
		err = fdt_pack(buf);
	if (err) {
		pr_err("dtoverlay: '%s' failed at '%s': %s, none applied\n",
		       dtoverlay_list, i ? sel[i - 1]->name : "-",
		       fdt_strerror(err));
		return fdt;
	}

	pr_info("dtoverlay: applied %s\n", dtoverlay_list);
	return buf;
}
