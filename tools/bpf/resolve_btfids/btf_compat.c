// SPDX-License-Identifier: GPL-2.0
/*
 * Minimal BTF reader for resolve_btfids.
 *
 * The host libbpf in this tree loads BTF through bpf(2) in btf__new(), which
 * is not usable from a build tool. Parse the .BTF ELF section directly.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <gelf.h>
#include <libelf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <uapi/linux/btf.h>

#include "btf_compat.h"

#define BTF_COMPAT_MAGIC 0xeb9f
/* The in-tree UAPI BTF_INFO_KIND masks with 0x0f, which truncates the
 * newer 5-bit kind numbers (DECL_TAG 17, TYPE_TAG 18, ENUM64 19) emitted
 * by pahole >= 1.23.  Kind occupies bits 24..30; bit 31 is kflag.
 */
#define BTF_COMPAT_INFO_KIND(info) (((info) >> 24) & 0x7f)
#define BTF_COMPAT_INFO_VLEN(info) ((info) & 0xffff)
#define BTF_KIND_FUNC       12
#define BTF_KIND_FUNC_PROTO 13
#define BTF_KIND_VAR        14
#define BTF_KIND_DATASEC    15
#define BTF_KIND_FLOAT      16
#define BTF_KIND_DECL_TAG   17
#define BTF_KIND_TYPE_TAG   18
#define BTF_KIND_ENUM64     19

struct btf_compat {
	uint8_t *data;
	size_t size;
	const struct btf_type **types;
	uint32_t nr_types;
	const char *strings;
	uint32_t str_len;
};

static size_t type_extra(const struct btf_type *type)
{
	uint32_t kind = BTF_COMPAT_INFO_KIND(type->info);
	uint32_t vlen = BTF_COMPAT_INFO_VLEN(type->info);

	switch (kind) {
	case BTF_KIND_INT:
	case BTF_KIND_VAR:
		return 4;
	case BTF_KIND_ARRAY:
		return sizeof(struct btf_array);
	case BTF_KIND_STRUCT:
	case BTF_KIND_UNION:
		return vlen * sizeof(struct btf_member);
	case BTF_KIND_ENUM:
	case BTF_KIND_FUNC_PROTO:
		return vlen * 8;
	case BTF_KIND_DATASEC:
		return vlen * 12;
	case BTF_KIND_DECL_TAG:
		/* struct btf_decl_tag: __s32 component_idx */
		return 4;
	case BTF_KIND_TYPE_TAG:
		return 0;
	case BTF_KIND_ENUM64:
		return vlen * 12;
	default:
		if (kind > BTF_KIND_DATASEC)
			fprintf(stderr, "btf_compat: unsupported kind %u (vlen %u)\n",
				kind, vlen);
		return 0;
	}
}

static uint8_t *read_btf_section(const char *path, size_t *size)
{
	Elf *elf;
	Elf_Scn *scn;
	GElf_Shdr sh;
	Elf_Data *data;
	size_t shstrndx;
	const char *name;
	uint8_t *copy;
	int fd;

	fd = open(path, O_RDONLY);
	if (fd < 0)
		return NULL;
	if (elf_version(EV_CURRENT) == EV_NONE)
		goto out_fd;
	elf = elf_begin(fd, ELF_C_READ, NULL);
	if (!elf)
		goto out_fd;
	if (elf_getshdrstrndx(elf, &shstrndx) < 0)
		goto out_elf;

	scn = NULL;
	while ((scn = elf_nextscn(elf, scn)) != NULL) {
		if (gelf_getshdr(scn, &sh) != &sh)
			goto out_elf;
		name = elf_strptr(elf, shstrndx, sh.sh_name);
		if (!name || strcmp(name, ".BTF"))
			continue;
		data = elf_getdata(scn, NULL);
		if (!data || !data->d_buf || !data->d_size)
			goto out_elf;
		copy = malloc(data->d_size);
		if (!copy)
			goto out_elf;
		memcpy(copy, data->d_buf, data->d_size);
		*size = data->d_size;
		elf_end(elf);
		close(fd);
		return copy;
	}

out_elf:
	elf_end(elf);
out_fd:
	close(fd);
	return NULL;
}

struct btf_compat *btf_compat_load(const char *path)
{
	const struct btf_header *hdr;
	struct btf_compat *btf;
	uint8_t *cursor;
	uint8_t *end;
	uint32_t i;
	size_t len;

	btf = calloc(1, sizeof(*btf));
	if (!btf)
		return NULL;
	btf->data = read_btf_section(path, &btf->size);
	if (!btf->data) {
		fprintf(stderr, "btf_compat: no .BTF section in %s\n", path);
		goto fail;
	}

	if (btf->size < sizeof(*hdr)) {
		fprintf(stderr, "btf_compat: BTF section too small\n");
		goto fail;
	}
	hdr = (const struct btf_header *)btf->data;
	if (hdr->magic != BTF_COMPAT_MAGIC || hdr->version != 1 ||
	    hdr->hdr_len < sizeof(*hdr) || hdr->hdr_len > btf->size ||
	    hdr->type_off > btf->size - hdr->hdr_len ||
	    hdr->type_len > btf->size - hdr->hdr_len - hdr->type_off ||
	    hdr->str_off > btf->size - hdr->hdr_len ||
	    hdr->str_len > btf->size - hdr->hdr_len - hdr->str_off) {
		fprintf(stderr, "btf_compat: bad header magic=%x ver=%u hdr=%u type=%u/%u str=%u/%u size=%zu\n",
			hdr->magic, hdr->version, hdr->hdr_len, hdr->type_off,
			hdr->type_len, hdr->str_off, hdr->str_len, btf->size);
		goto fail;
	}

	btf->strings = (const char *)(btf->data + hdr->hdr_len + hdr->str_off);
	btf->str_len = hdr->str_len;
	if (!btf->str_len || btf->strings[0]) {
		fprintf(stderr, "btf_compat: bad string section\n");
		goto fail;
	}

	cursor = btf->data + hdr->hdr_len + hdr->type_off;
	end = cursor + hdr->type_len;
	while (cursor + sizeof(struct btf_type) <= end) {
		const struct btf_type *type = (const void *)cursor;
		size_t extra = type_extra(type);

		if (extra > (size_t)(end - cursor) - sizeof(struct btf_type)) {
			fprintf(stderr, "btf_compat: type %u overruns section\n",
				btf->nr_types + 1);
			goto fail;
		}
		btf->types = realloc(btf->types,
				     (btf->nr_types + 1) * sizeof(*btf->types));
		if (!btf->types)
			goto fail;
		btf->types[btf->nr_types++] = type;
		cursor += (sizeof(*type) + extra + 3) & ~3u;
	}
	if (!btf->nr_types) {
		fprintf(stderr, "btf_compat: no types\n");
		goto fail;
	}
	for (i = 0; i < btf->nr_types; i++) {
		const struct btf_type *type = btf->types[i];

		if (type->name_off && type->name_off >= btf->str_len)
			fprintf(stderr, "btf_compat: warning: type %u name_off %u out of range\n",
				i + 1, type->name_off);
	}
	len = strlen(btf->strings + btf->str_len - 1);
	(void)len;
	return btf;

fail:
	btf_compat_free(btf);
	return NULL;
}

const struct btf_type *btf_compat_type_by_id(const struct btf_compat *btf,
					     uint32_t id)
{
	if (!btf || !id || id > btf->nr_types)
		return NULL;
	return btf->types[id - 1];
}

const char *btf_compat_name_by_offset(const struct btf_compat *btf,
				      uint32_t offset)
{
	if (!btf || offset >= btf->str_len)
		return NULL;
	return btf->strings + offset;
}

uint32_t btf_compat_nr_types(const struct btf_compat *btf)
{
	return btf ? btf->nr_types : 0;
}

void btf_compat_free(struct btf_compat *btf)
{
	if (!btf)
		return;
	free(btf->types);
	free(btf->data);
	free(btf);
}
