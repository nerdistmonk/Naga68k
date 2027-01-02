/*
 *  hfs.h - make a Mac (HFS) disk image, and read one back
 */

#ifndef HFS_H
#define HFS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define HFS_NAME_MAX 31		/* of a file or folder */
#define HFS_VOLUME_NAME_MAX 27
#define HFS_ROOT_ID 2
#define HFS_FIRST_ID 16

typedef struct {
	uint16_t start, count;	/* in allocation blocks */
} hfs_extent;

typedef struct {
	uint32_t size;
	int num_extents;
	hfs_extent *extents;	/* only set when reading */
} hfs_fork;

typedef struct {
	uint32_t id, parent;
	bool dir;
	uint8_t name_len;
	uint8_t name[HFS_NAME_MAX];	/* MacRoman, not terminated */
	uint8_t finfo[32];	/* FInfo and FXInfo, or DInfo and DXInfo */
	uint32_t created, modified;	/* Mac time */
	hfs_fork data, rsrc;
	/* for writing: where each fork comes from, NULL if empty */
	const char *data_path, *rsrc_path;
} hfs_item;

typedef struct {
	uint32_t created;	/* tells one disk from another */
	uint32_t block_size;
	uint32_t first_block;	/* sector of allocation block 0 */
	FILE *file;
	hfs_item *items;
	size_t count;
} hfs_volume;

/*
 *  Writes a volume holding items into out, which is emptied first.  Every
 *  parent must be the root or an earlier item.  Items need not be sorted.
 *  spare is the room to leave free, in bytes.
 *  Returns false and explains in error.
 */
bool hfs_write(FILE *out, const uint8_t *name, size_t name_len,
	uint32_t created, const hfs_item *items, size_t count, uint64_t spare,
	char *error, size_t error_size);

/* Reads the catalog of a volume; false if it cannot be trusted */
bool hfs_read(hfs_volume *volume, FILE *file);
void hfs_close(hfs_volume *volume);

/* Copies a fork to out, which may be NULL; hash may be NULL */
bool hfs_copy_fork(const hfs_volume *volume, const hfs_fork *fork, FILE *out,
	uint64_t *hash);

#define HFS_HASH_START UINT64_C(0xcbf29ce484222325)
uint64_t hfs_hash(uint64_t hash, const void *bytes, size_t size);

int hfs_compare_names(const uint8_t *a, size_t a_len,
	const uint8_t *b, size_t b_len);

#endif
