/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __BTF_COMPAT_H
#define __BTF_COMPAT_H

#include <stdint.h>
#include <uapi/linux/btf.h>

struct btf_compat;

struct btf_compat *btf_compat_load(const char *path);
const struct btf_type *btf_compat_type_by_id(const struct btf_compat *btf,
					     uint32_t id);
const char *btf_compat_name_by_offset(const struct btf_compat *btf,
				      uint32_t offset);
uint32_t btf_compat_nr_types(const struct btf_compat *btf);
void btf_compat_free(struct btf_compat *btf);

#endif
