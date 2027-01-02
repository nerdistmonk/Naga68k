/*
 *  hfs.c - make a Mac (HFS) disk image, and read one back
 *
 *  Layout after Inside Macintosh: Files.  Only what a freshly made volume
 *  needs is written; reading copes with whatever the Mac does to it later.
 */

#include "hfs.h"
#include "hfsorder.h"

#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#define SECTOR 512
#define NODE 512
#define MAX_BLOCKS 65535u
#define MAX_VOLUME ((uint64_t)2047 << 20)
#define CATALOG_NODES 2048u	/* what the header node's map can cover */
#define EXTENTS_NODES 128u
#define CATALOG_KEY 37
#define EXTENTS_KEY 7

#define DIR_RECORD 70
#define FILE_RECORD 102
#define THREAD_RECORD 46
#define INDEX_RECORD (1 + CATALOG_KEY + 4)

enum { DIR_TYPE = 1, FILE_TYPE, DIR_THREAD_TYPE, FILE_THREAD_TYPE };
enum { LEAF_NODE = 0xff, INDEX_NODE = 0, HEADER_NODE = 1 };

static void put16(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

static void put32(uint8_t *p, uint32_t v)
{
	put16(p, v >> 16);
	put16(p + 2, v);
}

static uint32_t get16(const uint8_t *p)
{
	return (uint32_t)p[0] << 8 | p[1];
}

static uint32_t get32(const uint8_t *p)
{
	return get16(p) << 16 | get16(p + 2);
}

uint64_t hfs_hash(uint64_t hash, const void *bytes, size_t size)
{
	const uint8_t *p = bytes;

	while (size--)
		hash = (hash ^ *p++) * UINT64_C(0x100000001b3);
	return hash;
}

int hfs_compare_names(const uint8_t *a, size_t a_len,
	const uint8_t *b, size_t b_len)
{
	size_t n = a_len < b_len ? a_len : b_len;

	for (size_t i = 0; i < n; i++)
		if (hfs_order[a[i]] != hfs_order[b[i]])
			return hfs_order[a[i]] - hfs_order[b[i]];
	return (a_len > b_len) - (a_len < b_len);
}

/*
 *  Writing
 */

typedef struct {
	uint32_t parent;
	uint8_t name_len;
	const uint8_t *name;
	int size;		/* of the data after the key */
	uint8_t data[FILE_RECORD];
} record;

static int compare_records(const void *a, const void *b)
{
	const record *x = a, *y = b;

	if (x->parent != y->parent)
		return x->parent < y->parent ? -1 : 1;
	return hfs_compare_names(x->name, x->name_len, y->name, y->name_len);
}

/* a key's length byte, reserved byte, parent and name, padded to even */
static int key_space(const record *r)
{
	return (1 + 6 + r->name_len + 1) & ~1;
}

static void put_key(uint8_t *p, const record *r, int key_length)
{
	p[0] = (uint8_t)key_length;
	p[1] = 0;
	put32(p + 2, r->parent);
	p[6] = r->name_len;
	memcpy(p + 7, r->name, r->name_len);
}

typedef struct {
	uint8_t *node;
	int records, used;
} node_writer;

static void node_start(node_writer *w, uint8_t *node, int type, int height)
{
	w->node = node;
	w->records = 0;
	w->used = 14;
	memset(node, 0, NODE);
	node[8] = (uint8_t)type;
	node[9] = (uint8_t)height;
	put16(node + NODE - 2, 14);
}

static bool node_fits(const node_writer *w, int size)
{
	/* the offsets at the end have one more entry than there are records */
	return w->used + size <= NODE - 2 * (w->records + 2);
}

static uint8_t *node_add(node_writer *w, int size)
{
	uint8_t *p = w->node + w->used;

	w->used += size;
	w->records++;
	put16(w->node + 10, (uint32_t)w->records);
	put16(w->node + NODE - 2 * (w->records + 1), (uint32_t)w->used);
	return p;
}

/* the first node of a B-tree, which describes the rest */
static void header_node(uint8_t *node, uint32_t depth, uint32_t root,
	uint32_t records, uint32_t first_leaf, uint32_t last_leaf,
	int key_length, uint32_t nodes, uint32_t used)
{
	node_writer w;
	uint8_t *p;

	node_start(&w, node, HEADER_NODE, 0);
	p = node_add(&w, 106);
	put16(p, depth);
	put32(p + 2, root);
	put32(p + 6, records);
	put32(p + 10, first_leaf);
	put32(p + 14, last_leaf);
	put16(p + 18, NODE);
	put16(p + 20, (uint32_t)key_length);
	put32(p + 22, nodes);
	put32(p + 26, nodes - used);
	node_add(&w, 128);
	/* the map of nodes in use fills the rest */
	p = node + w.used;
	w.records++;
	put16(node + 10, (uint32_t)w.records);
	put16(node + NODE - 8, NODE - 8);
	for (uint32_t i = 0; i < used; i++)
		p[i / 8] |= (uint8_t)(0x80 >> (i % 8));
}

/*
 *  Builds the catalog from sorted records: the leaves, then each level of
 *  index over the one below until one node remains.
 */
static bool build_catalog(uint8_t *tree, uint32_t nodes, const record *records,
	size_t count)
{
	typedef struct {
		const record *first;
		uint32_t node;
	} child;
	child *level = malloc(count * sizeof *level);
	child *next = malloc(count * sizeof *next);
	uint32_t used = 1, first_leaf = 1, last_leaf;
	uint32_t depth = 1;
	size_t n = 0;
	node_writer w = { NULL, 0, 0 };
	bool ok = false;

	if (!level || !next)
		goto done;
	for (size_t i = 0; i < count; i++) {
		const record *r = &records[i];
		int size = key_space(r) + r->size;

		if (!w.node || !node_fits(&w, size)) {
			if (used >= nodes)
				goto done;
			if (w.node) {
				put32(w.node, used);
				node_start(&w, tree + used * NODE, LEAF_NODE, 1);
				put32(w.node + 4, used - 1);
			} else {
				node_start(&w, tree + used * NODE, LEAF_NODE, 1);
			}
			level[n].first = r;
			level[n++].node = used++;
		}
		uint8_t *p = node_add(&w, size);
		put_key(p, r, 6 + r->name_len);
		memcpy(p + key_space(r), r->data, (size_t)r->size);
	}
	last_leaf = used - 1;

	while (n > 1) {
		size_t m = 0;
		uint8_t *previous = NULL;

		depth++;
		w.node = NULL;
		for (size_t i = 0; i < n; i++) {
			if (!w.node || !node_fits(&w, INDEX_RECORD)) {
				if (used >= nodes)
					goto done;
				if (previous)
					put32(previous, used);
				node_start(&w, tree + used * NODE, INDEX_NODE,
					(int)depth);
				if (previous)
					put32(w.node + 4, (uint32_t)
						((previous - tree) / NODE));
				previous = w.node;
				next[m].first = level[i].first;
				next[m++].node = used++;
			}
			/* index keys are all the longest length */
			uint8_t *p = node_add(&w, INDEX_RECORD);
			put_key(p, level[i].first, CATALOG_KEY);
			put32(p + 1 + CATALOG_KEY, level[i].node);
		}
		memcpy(level, next, m * sizeof *level);
		n = m;
	}
	header_node(tree, depth, level[0].node, (uint32_t)count, first_leaf,
		last_leaf, CATALOG_KEY, nodes, used);
	ok = true;
done:
	free(level);
	free(next);
	return ok;
}

static uint32_t blocks_for(uint64_t bytes, uint32_t block_size)
{
	return (uint32_t)((bytes + block_size - 1) / block_size);
}

static bool write_at(FILE *out, uint64_t offset, const void *bytes, size_t size)
{
	return fseeko(out, (off_t)offset, SEEK_SET) == 0
		&& fwrite(bytes, 1, size, out) == size;
}

/* the file may have changed size since it was measured */
static bool copy_in(FILE *out, uint64_t offset, const char *path, uint32_t size)
{
	uint8_t buffer[16384];
	FILE *in = fopen(path, "rb");
	bool ok = in && fseeko(out, (off_t)offset, SEEK_SET) == 0;

	while (ok && size) {
		size_t n = size < sizeof buffer ? size : sizeof buffer;

		ok = fread(buffer, 1, n, in) == n
			&& fwrite(buffer, 1, n, out) == n;
		size -= (uint32_t)n;
	}
	if (in)
		fclose(in);
	return ok;
}

bool hfs_write(FILE *out, const uint8_t *name, size_t name_len,
	uint32_t created, const hfs_item *items, size_t count, uint64_t spare,
	char *error, size_t error_size)
{
	uint64_t total_bytes = 0, volume_bytes;
	uint32_t block_size, blocks, used_blocks, tree_blocks, extents_blocks;
	uint32_t next_id = HFS_FIRST_ID, root_items = 0, root_files = 0;
	uint32_t root_dirs = 0, files = 0, dirs = 0;
	uint32_t *start = NULL, *rstart = NULL, *valence = NULL;
	record *records = NULL;
	uint8_t *catalog = NULL, *bitmap = NULL;
	size_t n = 0;
	bool ok = false;

	snprintf(error, error_size, "Not enough memory.");
	for (size_t i = 0; i < count; i++)
		total_bytes += (uint64_t)items[i].data.size + items[i].rsrc.size;

	/* the smallest allocation block that 16 bits can count */
	for (block_size = SECTOR;; block_size += SECTOR) {
		uint64_t need = 0;

		for (size_t i = 0; i < count; i++)
			need += (uint64_t)blocks_for(items[i].data.size, block_size)
				+ blocks_for(items[i].rsrc.size, block_size);
		/* whole blocks, no bigger than the header node can map */
		tree_blocks = CATALOG_NODES * NODE / block_size;
		extents_blocks = blocks_for(EXTENTS_NODES * NODE, block_size);
		need += tree_blocks + extents_blocks;
		need += blocks_for(spare, block_size);
		volume_bytes = need * block_size;
		if (total_bytes > MAX_VOLUME || volume_bytes > MAX_VOLUME) {
			snprintf(error, error_size,
				"The folder is too big: a Mac disk holds less than 2GB.");
			return false;
		}
		if (need <= MAX_BLOCKS) {
			blocks = (uint32_t)need;
			break;
		}
	}

	uint32_t catalog_nodes = tree_blocks * block_size / NODE;

	records = calloc(2 * count + 2, sizeof *records);
	catalog = calloc(CATALOG_NODES, NODE);
	bitmap = calloc((blocks + 4095) / 4096, SECTOR);
	start = calloc(count + 1, sizeof *start);
	rstart = calloc(count + 1, sizeof *rstart);
	valence = calloc(count + 1, sizeof *valence);
	if (!records || !catalog || !bitmap || !start || !rstart || !valence)
		goto done;

	uint32_t bitmap_sectors = (blocks + 4095) / 4096;
	uint32_t first_block = 3 + bitmap_sectors;
	uint32_t extents_start = 0, catalog_start = extents_blocks;

	used_blocks = extents_blocks + tree_blocks;
	for (size_t i = 0; i < count; i++) {
		start[i] = used_blocks;
		used_blocks += blocks_for(items[i].data.size, block_size);
		rstart[i] = used_blocks;
		used_blocks += blocks_for(items[i].rsrc.size, block_size);
		if (items[i].id >= next_id)
			next_id = items[i].id + 1;
	}

	/* how many each folder holds */
	for (size_t i = 0; i < count; i++) {
		if (items[i].parent == HFS_ROOT_ID) {
			root_items++;
			if (items[i].dir)
				root_dirs++;
			else
				root_files++;
		}
		if (items[i].dir)
			dirs++;
		else
			files++;
		for (size_t j = 0; j < i; j++)
			if (items[j].id == items[i].parent) {
				valence[j]++;
				break;
			}
	}

	for (size_t i = 0; i < count; i++) {
		const hfs_item *item = &items[i];
		record *r = &records[n++];

		r->parent = item->parent;
		r->name = item->name;
		r->name_len = item->name_len;
		if (item->dir) {
			r->data[0] = DIR_TYPE;
			put16(r->data + 4, valence[i]);
			put32(r->data + 6, item->id);
			put32(r->data + 10, item->created);
			put32(r->data + 14, item->modified);
			memcpy(r->data + 22, item->finfo, 32);
			r->size = DIR_RECORD;

			record *thread = &records[n++];
			thread->parent = item->id;
			thread->name = item->name;	/* unused: length is 0 */
			thread->data[0] = DIR_THREAD_TYPE;
			put32(thread->data + 10, item->parent);
			thread->data[14] = item->name_len;
			memcpy(thread->data + 15, item->name, item->name_len);
			thread->size = THREAD_RECORD;
		} else {
			r->data[0] = FILE_TYPE;
			memcpy(r->data + 4, item->finfo, 16);
			put32(r->data + 20, item->id);
			uint32_t data = blocks_for(item->data.size, block_size);
			uint32_t rsrc = blocks_for(item->rsrc.size, block_size);
			put32(r->data + 26, item->data.size);
			put32(r->data + 30, data * block_size);
			put32(r->data + 36, item->rsrc.size);
			put32(r->data + 40, rsrc * block_size);
			put32(r->data + 44, item->created);
			put32(r->data + 48, item->modified);
			memcpy(r->data + 56, item->finfo + 16, 16);
			if (data) {
				put16(r->data + 74, start[i]);
				put16(r->data + 76, data);
			}
			if (rsrc) {
				put16(r->data + 86, rstart[i]);
				put16(r->data + 88, rsrc);
			}
			r->size = FILE_RECORD;
		}
	}
	{
		record *r = &records[n++];

		r->parent = 1;
		r->name = name;
		r->name_len = (uint8_t)name_len;
		r->data[0] = DIR_TYPE;
		put16(r->data + 4, root_items);
		put32(r->data + 6, HFS_ROOT_ID);
		put32(r->data + 10, created);
		put32(r->data + 14, created);
		r->size = DIR_RECORD;

		r = &records[n++];
		r->parent = HFS_ROOT_ID;
		r->name = name;
		r->data[0] = DIR_THREAD_TYPE;
		put32(r->data + 10, 1);
		r->data[14] = (uint8_t)name_len;
		memcpy(r->data + 15, name, name_len);
		r->size = THREAD_RECORD;
	}
	qsort(records, n, sizeof *records, compare_records);
	if (!build_catalog(catalog, catalog_nodes, records, n)) {
		snprintf(error, error_size, "The folder holds too many files.");
		goto done;
	}

	for (uint32_t i = 0; i < used_blocks; i++)
		bitmap[i / 8] |= (uint8_t)(0x80 >> (i % 8));

	uint8_t extents_header[NODE];
	header_node(extents_header, 0, 0, 0, 0, 0, EXTENTS_KEY,
		extents_blocks * block_size / NODE, 1);

	uint8_t mdb[SECTOR] = { 0 };
	put16(mdb, 0x4244);
	put32(mdb + 2, created);
	put32(mdb + 6, created);
	put16(mdb + 10, 0x0100);	/* unmounted properly */
	put16(mdb + 12, root_files);
	put16(mdb + 14, 3);
	put16(mdb + 18, blocks);
	put32(mdb + 20, block_size);
	put32(mdb + 24, block_size * 4);
	put16(mdb + 28, first_block);
	put32(mdb + 30, next_id);
	put16(mdb + 34, blocks - used_blocks);
	mdb[36] = (uint8_t)name_len;
	memcpy(mdb + 37, name, name_len);
	put32(mdb + 74, extents_blocks * block_size);
	put32(mdb + 78, tree_blocks * block_size);
	put16(mdb + 82, root_dirs);
	put32(mdb + 84, files);
	put32(mdb + 88, dirs);
	put32(mdb + 130, extents_blocks * block_size);
	put16(mdb + 134, extents_start);
	put16(mdb + 136, extents_blocks);
	put32(mdb + 146, tree_blocks * block_size);
	put16(mdb + 150, catalog_start);
	put16(mdb + 152, tree_blocks);

	uint64_t data_offset = (uint64_t)first_block * SECTOR;
	/* two spare sectors at the end: the MDB's copy and an unused one */
	uint64_t size = data_offset + (uint64_t)blocks * block_size + 2 * SECTOR;

	snprintf(error, error_size, "The disk could not be written.");
	rewind(out);
	if (fflush(out) != 0 || ftruncate(fileno(out), 0) != 0
		|| ftruncate(fileno(out), (off_t)size) != 0
		|| !write_at(out, 2 * SECTOR, mdb, SECTOR)
		|| !write_at(out, size - 2 * SECTOR, mdb, SECTOR)
		|| !write_at(out, 3 * SECTOR, bitmap, (size_t)bitmap_sectors * SECTOR)
		|| !write_at(out, data_offset, extents_header, NODE)
		|| !write_at(out, data_offset + (uint64_t)catalog_start * block_size,
			catalog, (size_t)catalog_nodes * NODE))
		goto done;
	for (size_t i = 0; i < count; i++) {
		const hfs_item *item = &items[i];

		if (item->dir)
			continue;
		if ((item->data.size && !copy_in(out, data_offset
				+ (uint64_t)start[i] * block_size,
				item->data_path, item->data.size))
			|| (item->rsrc.size && !copy_in(out, data_offset
				+ (uint64_t)rstart[i] * block_size,
				item->rsrc_path, item->rsrc.size)))
		{
			snprintf(error, error_size, "Cannot read %s",
				item->data.size ? item->data_path : item->rsrc_path);
			goto done;
		}
	}
	ok = fflush(out) == 0;
done:
	free(records);
	free(catalog);
	free(bitmap);
	free(start);
	free(rstart);
	free(valence);
	return ok;
}

/*
 *  Reading: the disk may hold anything, so every number is checked
 */

static bool read_at(FILE *file, uint64_t offset, void *bytes, size_t size)
{
	return fseeko(file, (off_t)offset, SEEK_SET) == 0
		&& fread(bytes, 1, size, file) == size;
}

bool hfs_copy_fork(const hfs_volume *volume, const hfs_fork *fork, FILE *out,
	uint64_t *hash)
{
	uint8_t buffer[16384];
	uint32_t left = fork->size;

	for (int i = 0; i < fork->num_extents && left; i++) {
		uint64_t offset = (uint64_t)volume->first_block * SECTOR
			+ (uint64_t)fork->extents[i].start * volume->block_size;
		uint64_t length = (uint64_t)fork->extents[i].count
			* volume->block_size;

		while (length && left) {
			size_t n = left < sizeof buffer ? left : sizeof buffer;

			if (n > length)
				n = (size_t)length;
			if (!read_at(volume->file, offset, buffer, n))
				return false;
			if (out && fwrite(buffer, 1, n, out) != n)
				return false;
			if (hash)
				*hash = hfs_hash(*hash, buffer, n);
			offset += n;
			length -= n;
			left -= (uint32_t)n;
		}
	}
	return left == 0;
}

static bool add_extents(hfs_fork *fork, const uint8_t *three)
{
	for (int i = 0; i < 3; i++) {
		uint32_t count = get16(three + 4 * i + 2);

		if (!count)
			break;
		if (fork->num_extents >= 4096)
			return false;
		hfs_extent *e = realloc(fork->extents,
			(size_t)(fork->num_extents + 1) * sizeof *e);
		if (!e)
			return false;
		e[fork->num_extents].start = (uint16_t)get16(three + 4 * i);
		e[fork->num_extents].count = (uint16_t)count;
		fork->extents = e;
		fork->num_extents++;
	}
	return true;
}

static uint64_t fork_blocks(const hfs_fork *fork)
{
	uint64_t n = 0;

	for (int i = 0; i < fork->num_extents; i++)
		n += fork->extents[i].count;
	return n;
}

typedef bool (*leaf_function)(void *context, const uint8_t *key, int key_size,
	const uint8_t *data, int data_size);

/* calls function for every record in the leaves of a B-tree held in a fork */
static bool walk_leaves(const hfs_volume *volume, const hfs_fork *fork,
	leaf_function function, void *context)
{
	FILE *copy = tmpfile();
	uint8_t node[NODE];
	bool ok = copy && hfs_copy_fork(volume, fork, copy, NULL)
		&& read_at(copy, 0, node, NODE);
	uint32_t nodes = fork->size / NODE;
	uint32_t next = ok ? get32(node + 14 + 10) : 0;

	if (ok && get16(node + 14 + 18) != NODE)
		ok = false;
	for (uint32_t seen = 0; ok && next; seen++) {
		if (seen >= nodes || next >= nodes
			|| !read_at(copy, (uint64_t)next * NODE, node, NODE)
			|| node[8] != LEAF_NODE || get16(node + 10) > NODE / 4)
		{
			ok = false;
			break;
		}
		uint32_t records = get16(node + 10);
		for (uint32_t i = 0; ok && i < records; i++) {
			uint32_t from = get16(node + NODE - 2 * (i + 1));
			uint32_t to = get16(node + NODE - 2 * (i + 2));

			if (from < 14 || to <= from
				|| to > NODE - 2 * (records + 1))
			{
				ok = false;
				break;
			}
			int key = node[from];
			int space = (1 + key + 1) & ~1;
			if (!key)
				continue;	/* deleted */
			if ((uint32_t)space > to - from) {
				ok = false;
				break;
			}
			ok = function(context, node + from + 1, key,
				node + from + space, (int)(to - from) - space);
		}
		next = get32(node);
	}
	if (copy)
		fclose(copy);
	return ok;
}

static bool catalog_record(void *context, const uint8_t *key, int key_size,
	const uint8_t *data, int data_size)
{
	hfs_volume *volume = context;
	hfs_item item;

	if (key_size < 6 || data_size < 2)
		return false;
	if (data[0] != DIR_TYPE && data[0] != FILE_TYPE)
		return true;	/* a thread */
	memset(&item, 0, sizeof item);
	item.parent = get32(key + 1);
	item.name_len = key[5];
	if (item.parent == 1)
		return true;	/* the volume itself */
	if (!item.name_len || item.name_len > HFS_NAME_MAX
		|| 6 + item.name_len > key_size)
		return false;
	memcpy(item.name, key + 6, item.name_len);
	if (data[0] == DIR_TYPE) {
		if (data_size < DIR_RECORD)
			return false;
		item.dir = true;
		item.id = get32(data + 6);
		item.created = get32(data + 10);
		item.modified = get32(data + 14);
		memcpy(item.finfo, data + 22, 32);
	} else {
		if (data_size < FILE_RECORD)
			return false;
		item.id = get32(data + 20);
		item.data.size = get32(data + 26);
		item.rsrc.size = get32(data + 36);
		item.created = get32(data + 44);
		item.modified = get32(data + 48);
		memcpy(item.finfo, data + 4, 16);
		memcpy(item.finfo + 16, data + 56, 16);
		if (!add_extents(&item.data, data + 74)
			|| !add_extents(&item.rsrc, data + 86))
		{
			free(item.data.extents);
			free(item.rsrc.extents);
			return false;
		}
	}
	hfs_item *items = volume->count < 65536 ? realloc(volume->items,
		(volume->count + 1) * sizeof *items) : NULL;
	if (!items) {
		free(item.data.extents);
		free(item.rsrc.extents);
		return false;
	}
	volume->items = items;
	items[volume->count++] = item;
	return true;
}

typedef struct {
	uint32_t id;
	int type;		/* 0 data, 0xff resource */
	uint64_t block;		/* of the fork, that the record must start at */
	bool found;
	uint8_t extents[12];
} overflow;

static bool extents_record(void *context, const uint8_t *key, int key_size,
	const uint8_t *data, int data_size)
{
	overflow *o = context;

	if (key_size < EXTENTS_KEY || data_size < 12)
		return false;
	if (key[0] == o->type && get32(key + 1) == o->id
		&& get16(key + 5) == o->block)
	{
		memcpy(o->extents, data, 12);
		o->found = true;
	}
	return true;
}

/* extents beyond the three in the catalog */
static bool finish_fork(const hfs_volume *volume, const hfs_fork *tree,
	hfs_fork *fork, uint32_t id, int type)
{
	uint64_t need = ((uint64_t)fork->size + volume->block_size - 1)
		/ volume->block_size;

	while (fork_blocks(fork) < need) {
		overflow o = { id, type, fork_blocks(fork), false, { 0 } };
		int had = fork->num_extents;

		if (!walk_leaves(volume, tree, extents_record, &o) || !o.found
			|| !add_extents(fork, o.extents)
			|| fork->num_extents == had)
			return false;
	}
	return true;
}

bool hfs_read(hfs_volume *volume, FILE *file)
{
	uint8_t mdb[SECTOR];
	hfs_fork extents = { 0 }, catalog = { 0 };
	bool ok = false;

	memset(volume, 0, sizeof *volume);
	volume->file = file;
	if (fflush(file) != 0 || !read_at(file, 2 * SECTOR, mdb, SECTOR)
		|| get16(mdb) != 0x4244)
		return false;
	volume->created = get32(mdb + 2);
	volume->block_size = get32(mdb + 20);
	volume->first_block = get16(mdb + 28);
	if (!volume->block_size || volume->block_size % SECTOR)
		return false;

	extents.size = get32(mdb + 130);
	catalog.size = get32(mdb + 146);
	if (add_extents(&extents, mdb + 134) && add_extents(&catalog, mdb + 150)
		&& finish_fork(volume, &extents, &catalog, 4, 0)
		&& walk_leaves(volume, &catalog, catalog_record, volume))
	{
		ok = true;
		for (size_t i = 0; ok && i < volume->count; i++) {
			hfs_item *item = &volume->items[i];

			if (!item->dir)
				ok = finish_fork(volume, &extents, &item->data,
						item->id, 0)
					&& finish_fork(volume, &extents,
						&item->rsrc, item->id, 0xff);
		}
	}
	free(extents.extents);
	free(catalog.extents);
	if (!ok)
		hfs_close(volume);
	return ok;
}

void hfs_close(hfs_volume *volume)
{
	for (size_t i = 0; i < volume->count; i++) {
		free(volume->items[i].data.extents);
		free(volume->items[i].rsrc.extents);
	}
	free(volume->items);
	volume->items = NULL;
	volume->count = 0;
}
