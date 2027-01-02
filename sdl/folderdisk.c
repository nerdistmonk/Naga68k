/*
 *  folderdisk.c - a folder on the host, shown to the Mac as a disk
 *
 *  Resource forks and Finder information are kept inside the folder the way
 *  Basilisk68k keeps them, so one folder can serve both:
 *
 *    .macos/meta/<folder>/.rsrc/<name>  resource fork
 *    .macos/meta/<folder>/.finf/<name>  16 bytes FInfo, 16 bytes FXInfo
 *
 *  What the Mac deletes is moved to .macos/trash, never destroyed.
 */

#define _GNU_SOURCE

#include "folderdisk.h"
#include "hfs.h"

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define MAX_ITEMS 6000
#define MAX_DEPTH 48
#define SPARE (UINT64_C(100) << 20)	/* room left free on the disk */
#define MAX_TOTAL (UINT64_C(2048) << 20)
#define MAC_EPOCH 2082844800	/* 1904 to 1970, in seconds */
#define INITED_FLAG 0x0100

typedef struct {
	off_t size;		/* -1 if there is no file */
	struct timespec mtime;
} stamp;

/* one thing on the disk, and the host file it stands for */
typedef struct {
	uint32_t id, parent;
	bool dir;
	uint8_t name_len;
	uint8_t name[HFS_NAME_MAX];
	char *rel;		/* host path below the folder */
	uint64_t data_hash, rsrc_hash;
	uint8_t finfo[32];
	stamp data, rsrc;	/* the host files when last in step */
} entry;

typedef struct {
	entry *entries;
	size_t count;
} entry_list;

static struct {
	char *folder;
	entry_list list;
	uint32_t created;
} disk;

uint32_t FolderDisk_Created(void)
{
	return disk.created;
}

static void free_list(entry_list *list)
{
	for (size_t i = 0; i < list->count; i++)
		free(list->entries[i].rel);
	free(list->entries);
	list->entries = NULL;
	list->count = 0;
}

void FolderDisk_Free(void)
{
	free_list(&disk.list);
	free(disk.folder);
	disk.folder = NULL;
}

static entry *add_entry(entry_list *list)
{
	if ((list->count & (list->count + 1)) == 0) {
		entry *e = realloc(list->entries,
			(2 * list->count + 2) * sizeof *e);
		if (!e)
			return NULL;
		list->entries = e;
	}
	entry *e = &list->entries[list->count++];
	memset(e, 0, sizeof *e);
	e->data.size = e->rsrc.size = -1;
	return e;
}

__attribute__((format(printf, 1, 2)))
static char *format(const char *fmt, ...)
{
	va_list args;
	char *s = NULL;

	va_start(args, fmt);
	if (vasprintf(&s, fmt, args) < 0)
		s = NULL;
	va_end(args);
	return s;
}

static char *join(const char *dir, const char *name)
{
	return format("%s%s%s", dir, *dir && *name ? "/" : "", name);
}

/*
 *  Names
 */

static const uint16_t mac_roman[128] = {
	0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1,
	0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,
	0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3,
	0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,
	0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF,
	0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,
	0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211,
	0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8,
	0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB,
	0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,
	0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA,
	0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02,
	0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1,
	0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
	0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC,
	0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7
};

/* the next character of a UTF-8 string, '?' for bytes that are not one */
static uint32_t next_char(const char **p)
{
	const unsigned char *s = (const unsigned char *)*p;
	uint32_t c = *s++;
	int more = c < 0x80 ? 0 : (c & 0xe0) == 0xc0 ? 1
		: (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : -1;

	if (more > 0)
		c &= 0x3fu >> more;
	else if (more < 0)
		c = '?';
	for (; more > 0 && (*s & 0xc0) == 0x80; more--)
		c = c << 6 | (*s++ & 0x3fu);
	*p = (const char *)s;
	return more > 0 ? '?' : c;
}

/* a host name in MacRoman; returns the length, which may need shortening */
static size_t to_mac(const char *host, uint8_t *mac, size_t max)
{
	size_t n = 0;

	while (*host && n < max) {
		uint32_t c = next_char(&host);

		if (c == ':')
			c = '/';
		else if (c >= 0x80) {
			uint32_t i = 0;
			while (i < 128 && mac_roman[i] != c)
				i++;
			c = i < 128 ? 128 + i : '?';
		}
		mac[n++] = (uint8_t)c;
	}
	return n;
}

static void to_host(const uint8_t *mac, size_t length, char *host)
{
	char *out = host;

	for (size_t i = 0; i < length; i++) {
		uint32_t c = mac[i] < 128 ? mac[i] : mac_roman[mac[i] - 128];

		if (c == '/')
			c = ':';
		else if (!c || (c == '.' && i == 0))
			c = '_';	/* hidden names are left out */
		if (c < 0x80) {
			*out++ = (char)c;
		} else if (c < 0x800) {
			*out++ = (char)(0xc0 | c >> 6);
			*out++ = (char)(0x80 | (c & 0x3f));
		} else {
			*out++ = (char)(0xe0 | c >> 12);
			*out++ = (char)(0x80 | (c >> 6 & 0x3f));
			*out++ = (char)(0x80 | (c & 0x3f));
		}
	}
	*out = 0;
}

/*
 *  Fits a name into max bytes, keeping its extension, and gives it a number
 *  if that is needed to tell it from the others in the same folder.
 */
static void mac_name(const char *host, const hfs_item *items, size_t count,
	uint32_t parent, uint8_t *name, uint8_t *name_len, size_t max)
{
	uint8_t full[256];
	size_t n = to_mac(host, full, sizeof full);
	size_t extension = 0;

	for (size_t i = 1; i < n; i++)
		if (full[i] == '.' && n - i <= 8)
			extension = n - i;
	for (unsigned number = 1;; number++) {
		char mark[16] = "";
		size_t m = 0;

		if (number > 1)
			m = (size_t)snprintf(mark, sizeof mark, "~%u", number);
		size_t stem = n - extension;
		if (stem + m + extension > max)
			stem = max - m - extension;
		memcpy(name, full, stem);
		memcpy(name + stem, mark, m);
		memcpy(name + stem + m, full + n - extension, extension);
		*name_len = (uint8_t)(stem + m + extension);

		size_t i = 0;
		while (i < count && (items[i].parent != parent
			|| hfs_compare_names(items[i].name, items[i].name_len,
				name, *name_len) != 0))
			i++;
		if (i == count)
			return;
	}
}

/*
 *  Finder information
 */

#define CODE(a, b, c, d) ((uint32_t)(a) << 24 | (b) << 16 | (c) << 8 | (d))

static const struct {
	const char *extension;
	uint32_t type, creator;
} types[] = {
	{ ".Z", CODE('Z','I','V','M'), CODE('L','Z','I','V') },
	{ ".gz", CODE('G','z','i','p'), CODE('G','z','i','p') },
	{ ".hqx", CODE('T','E','X','T'), CODE('S','I','T','x') },
	{ ".bin", CODE('T','E','X','T'), CODE('S','I','T','x') },
	{ ".pdf", CODE('P','D','F',' '), CODE('C','A','R','O') },
	{ ".ps", CODE('T','E','X','T'), CODE('t','t','x','t') },
	{ ".sit", CODE('S','I','T','!'), CODE('S','I','T','x') },
	{ ".tar", CODE('T','A','R','F'), CODE('T','A','R',' ') },
	{ ".uu", CODE('T','E','X','T'), CODE('S','I','T','x') },
	{ ".uue", CODE('T','E','X','T'), CODE('S','I','T','x') },
	{ ".zip", CODE('Z','I','P',' '), CODE('Z','I','P',' ') },
	{ ".8svx", CODE('8','S','V','X'), CODE('S','N','D','M') },
	{ ".aifc", CODE('A','I','F','C'), CODE('T','V','O','D') },
	{ ".aiff", CODE('A','I','F','F'), CODE('T','V','O','D') },
	{ ".au", CODE('U','L','A','W'), CODE('T','V','O','D') },
	{ ".mid", CODE('M','I','D','I'), CODE('T','V','O','D') },
	{ ".midi", CODE('M','I','D','I'), CODE('T','V','O','D') },
	{ ".mp2", CODE('M','P','G',' '), CODE('T','V','O','D') },
	{ ".mp3", CODE('M','P','G',' '), CODE('T','V','O','D') },
	{ ".wav", CODE('W','A','V','E'), CODE('T','V','O','D') },
	{ ".bmp", CODE('B','M','P','f'), CODE('o','g','l','e') },
	{ ".gif", CODE('G','I','F','f'), CODE('o','g','l','e') },
	{ ".lbm", CODE('I','L','B','M'), CODE('G','K','O','N') },
	{ ".ilbm", CODE('I','L','B','M'), CODE('G','K','O','N') },
	{ ".jpg", CODE('J','P','E','G'), CODE('o','g','l','e') },
	{ ".jpeg", CODE('J','P','E','G'), CODE('o','g','l','e') },
	{ ".pict", CODE('P','I','C','T'), CODE('o','g','l','e') },
	{ ".png", CODE('P','N','G','f'), CODE('o','g','l','e') },
	{ ".sgi", CODE('.','S','G','I'), CODE('o','g','l','e') },
	{ ".tga", CODE('T','P','I','C'), CODE('o','g','l','e') },
	{ ".tif", CODE('T','I','F','F'), CODE('o','g','l','e') },
	{ ".tiff", CODE('T','I','F','F'), CODE('o','g','l','e') },
	{ ".htm", CODE('T','E','X','T'), CODE('M','O','S','S') },
	{ ".html", CODE('T','E','X','T'), CODE('M','O','S','S') },
	{ ".txt", CODE('T','E','X','T'), CODE('t','t','x','t') },
	{ ".rtf", CODE('T','E','X','T'), CODE('M','S','W','D') },
	{ ".c", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".C", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".cc", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".cpp", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".cxx", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".h", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".hh", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".hpp", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".hxx", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".s", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".S", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".i", CODE('T','E','X','T'), CODE('R','*','c','h') },
	{ ".mpg", CODE('M','P','E','G'), CODE('T','V','O','D') },
	{ ".mpeg", CODE('M','P','E','G'), CODE('T','V','O','D') },
	{ ".mov", CODE('M','o','o','V'), CODE('T','V','O','D') },
	{ ".fli", CODE('F','L','I',' '), CODE('T','V','O','D') },
	{ ".avi", CODE('V','f','W',' '), CODE('T','V','O','D') },
	{ ".qxd", CODE('X','D','O','C'), CODE('X','P','R','3') },
	{ ".hfv", CODE('D','D','i','m'), CODE('d','d','s','k') },
	{ ".dsk", CODE('D','D','i','m'), CODE('d','d','s','k') },
	{ ".img", CODE('r','o','h','d'), CODE('d','d','s','k') },
};

static void put_code(uint8_t *p, uint32_t code)
{
	p[0] = (uint8_t)(code >> 24);
	p[1] = (uint8_t)(code >> 16);
	p[2] = (uint8_t)(code >> 8);
	p[3] = (uint8_t)code;
}

/* what a file is taken to be when nothing has been recorded about it */
static void default_finfo(const char *host, bool dir, uint8_t *finfo)
{
	size_t length = strlen(host);

	memset(finfo, 0, 32);
	for (size_t i = 0; !dir && i < sizeof types / sizeof *types; i++) {
		size_t n = strlen(types[i].extension);

		if (length >= n && !strcmp(host + length - n, types[i].extension)) {
			put_code(finfo, types[i].type);
			put_code(finfo + 4, types[i].creator);
			break;
		}
	}
}

static uint32_t finder_flags(const uint8_t *finfo)
{
	return ((uint32_t)finfo[8] << 8 | finfo[9]) & ~(uint32_t)INITED_FLAG;
}

/* window and icon positions are not worth recording by themselves */
static bool same_finfo(const uint8_t *a, const uint8_t *b, bool dir)
{
	return finder_flags(a) == finder_flags(b)
		&& (dir || !memcmp(a, b, 8));
}

/*
 *  Host files
 */

/* where the parts of one item live, below a root laid out like the folder */
typedef struct {
	char *data, *finf, *rsrc, *meta;
} places;

static void free_places(places *p)
{
	free(p->data);
	free(p->finf);
	free(p->rsrc);
	free(p->meta);
}

static bool get_places(places *p, const char *root, const char *rel)
{
	const char *slash = strrchr(rel, '/');
	const char *name = slash ? slash + 1 : rel;
	int dir = slash ? (int)(slash - rel) : 0;
	const char *sep = slash ? "/" : "";

	p->data = join(root, rel);
	p->finf = format("%s/.macos/meta%s%.*s/.finf/%s", root, sep, dir, rel,
		name);
	p->rsrc = format("%s/.macos/meta%s%.*s/.rsrc/%s", root, sep, dir, rel,
		name);
	p->meta = format("%s/.macos/meta/%s", root, rel);
	if (p->data && p->finf && p->rsrc && p->meta)
		return true;
	free_places(p);
	return false;
}

static void make_parents(const char *path)
{
	char *copy = strdup(path);

	if (!copy)
		return;
	for (char *p = copy + 1; *p; p++)
		if (*p == '/') {
			*p = 0;
			mkdir(copy, 0777);
			*p = '/';
		}
	free(copy);
}

static bool exists(const char *path)
{
	struct stat st;

	return lstat(path, &st) == 0;
}

static stamp stamp_of(const char *path)
{
	struct stat st;
	stamp s = { -1, { 0, 0 } };

	if (lstat(path, &st) == 0 && S_ISREG(st.st_mode)) {
		s.size = st.st_size;
		s.mtime = st.st_mtim;
	}
	return s;
}

static uint64_t hash_file(const char *path)
{
	uint8_t buffer[16384];
	uint64_t hash = HFS_HASH_START;
	FILE *f = fopen(path, "rb");
	size_t n;

	if (f) {
		while ((n = fread(buffer, 1, sizeof buffer, f)) > 0)
			hash = hfs_hash(hash, buffer, n);
		fclose(f);
	}
	return hash;
}

/* whether a host file still holds what it did; a missing fork is empty */
static bool unchanged(const char *path, const stamp *was, uint64_t hash)
{
	stamp now = stamp_of(path);

	if (now.size == was->size && now.mtime.tv_sec == was->mtime.tv_sec
		&& now.mtime.tv_nsec == was->mtime.tv_nsec)
		return true;
	return hash_file(path) == hash;
}

static bool read_finf(const char *path, uint8_t *finfo)
{
	FILE *f = fopen(path, "rb");
	uint8_t bytes[32] = { 0 };
	bool ok = f && fread(bytes, 1, sizeof bytes, f) >= 16;

	if (f)
		fclose(f);
	if (ok)
		memcpy(finfo, bytes, 32);
	return ok;
}

/*
 *  Writes a file by way of a temporary one, so that the old contents stay
 *  until the new ones are complete.  The contents come from a fork of the
 *  volume, or from bytes.
 */
static bool save(const char *path, const hfs_volume *volume,
	const hfs_fork *fork, const uint8_t *bytes, size_t size)
{
	const char *slash = strrchr(path, '/');
	char *temporary = format("%.*s/.new-XXXXXX",
		slash ? (int)(slash - path) : 1, slash ? path : ".");
	struct stat st;
	mode_t mode = stat(path, &st) == 0 ? st.st_mode & 0777 : 0644;
	bool ok = false;

	make_parents(path);
	int fd = temporary ? mkstemp(temporary) : -1;
	FILE *f = fd >= 0 ? fdopen(fd, "wb") : NULL;
	if (f) {
		ok = volume ? hfs_copy_fork(volume, fork, f, NULL)
			: fwrite(bytes, 1, size, f) == size;
		ok = ok && fflush(f) == 0 && fchmod(fd, mode) == 0
			&& fsync(fd) == 0;
		ok = fclose(f) == 0 && ok;
		ok = ok && rename(temporary, path) == 0;
	} else if (fd >= 0) {
		close(fd);
	}
	if (!ok && fd >= 0)
		unlink(temporary);
	free(temporary);
	return ok;
}

/* renames an item with its metadata; nothing at the far end is replaced */
static bool move_item(const char *from_root, const char *from,
	const char *to_root, const char *to)
{
	places a, b;
	bool ok = false;

	if (!get_places(&a, from_root, from))
		return false;
	if (get_places(&b, to_root, to)) {
		make_parents(b.data);
		ok = !exists(b.data) && rename(a.data, b.data) == 0;
		if (ok) {
			const char *pairs[3][2] = { { a.finf, b.finf },
				{ a.rsrc, b.rsrc }, { a.meta, b.meta } };

			for (int i = 0; i < 3; i++) {
				if (exists(pairs[i][0]))
					make_parents(pairs[i][1]);
				/* stale metadata of a file since removed */
				else if (i < 2)
					unlink(pairs[i][1]);
				rename(pairs[i][0], pairs[i][1]);
			}
		}
		free_places(&b);
	}
	free_places(&a);
	return ok;
}

/* removes a folder the Mac removed, unless something else is in it */
static void remove_folder(const char *root, const char *rel)
{
	places p;

	if (!get_places(&p, root, rel))
		return;
	if (rmdir(p.data) == 0) {
		char *sub;

		unlink(p.finf);
		for (int i = 0; i < 2; i++)
			if ((sub = join(p.meta, i ? ".rsrc" : ".finf")) != NULL) {
				rmdir(sub);
				free(sub);
			}
		rmdir(p.meta);
	}
	free_places(&p);
}

/*
 *  Building
 */

typedef struct {
	const char *folder;
	hfs_item *items;
	entry_list list;
	size_t capacity;
	uint64_t total;
	char *message;
	size_t message_size;
} builder;

static int by_name(const struct dirent **a, const struct dirent **b)
{
	return strcmp((*a)->d_name, (*b)->d_name);
}

static int not_hidden(const struct dirent *e)
{
	return e->d_name[0] != '.';
}

static uint32_t mac_time(time_t t)
{
	struct tm local;

	localtime_r(&t, &local);
	return (uint32_t)(t + local.tm_gmtoff + MAC_EPOCH);
}

static bool scan(builder *b, const char *rel, uint32_t parent, int depth)
{
	char *path = join(b->folder, rel);
	struct dirent **names = NULL;
	int n = path ? scandir(path, &names, not_hidden, by_name) : -1;
	bool ok = n >= 0;

	if (!ok)
		snprintf(b->message, b->message_size, "Cannot read %s",
			path ? path : b->folder);
	for (int i = 0; ok && i < n; i++) {
		char *child = join(rel, names[i]->d_name);
		places p;
		struct stat st;

		if (!child || !get_places(&p, b->folder, child)) {
			free(child);
			ok = false;
			break;
		}
		/* links and other oddities are left out */
		if (lstat(p.data, &st) != 0
			|| (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode)))
		{
			free_places(&p);
			free(child);
			continue;
		}
		bool dir = S_ISDIR(st.st_mode);
		stamp data = stamp_of(p.data);
		stamp rsrc = { -1, { 0, 0 } };

		if (!dir) {
			rsrc = stamp_of(p.rsrc);
			b->total += (uint64_t)st.st_size
				+ (rsrc.size > 0 ? (uint64_t)rsrc.size : 0);
		}
		if (b->list.count >= MAX_ITEMS || depth >= MAX_DEPTH
			|| b->total >= MAX_TOTAL)
		{
			snprintf(b->message, b->message_size,
				"The folder %s", b->total >= MAX_TOTAL
				? "is too big: a Mac disk holds less than 2GB."
				: "holds too many files.");
			ok = false;
		}
		if (ok && b->list.count >= b->capacity) {
			size_t capacity = 2 * b->capacity + 64;
			hfs_item *items = realloc(b->items,
				capacity * sizeof *items);
			if (items) {
				b->items = items;
				b->capacity = capacity;
			} else {
				ok = false;
			}
		}
		size_t index = b->list.count;
		entry *e = ok ? add_entry(&b->list) : NULL;
		if (e) {
			hfs_item *item = &b->items[index];

			memset(item, 0, sizeof *item);
			item->id = (uint32_t)(HFS_FIRST_ID + index);
			item->parent = parent;
			item->dir = dir;
			mac_name(names[i]->d_name, b->items, index, parent,
				item->name, &item->name_len, HFS_NAME_MAX);
			item->created = item->modified = mac_time(st.st_mtime);
			if (!read_finf(p.finf, item->finfo))
				default_finfo(names[i]->d_name, dir, item->finfo);
			/* so that the Finder takes note of it */
			item->finfo[8] &= (uint8_t)~(INITED_FLAG >> 8);

			e->id = item->id;
			e->parent = parent;
			e->dir = dir;
			e->name_len = item->name_len;
			memcpy(e->name, item->name, item->name_len);
			memcpy(e->finfo, item->finfo, 32);
			e->rel = child;
			e->data = dir ? (stamp){ -1, { 0, 0 } } : data;
			e->rsrc = rsrc;
			if (!dir) {
				item->data.size = (uint32_t)st.st_size;
				item->data_path = p.data;
				p.data = NULL;
				if (rsrc.size > 0) {
					item->rsrc.size = (uint32_t)rsrc.size;
					item->rsrc_path = p.rsrc;
					p.rsrc = NULL;
				}
			}
			if (dir)
				ok = scan(b, child, item->id, depth + 1);
		} else {
			free(child);
			ok = false;
		}
		free_places(&p);
	}
	for (int i = 0; i < n; i++)
		free(names[i]);
	free(names);
	free(path);
	return ok;
}

static const hfs_item *find_item(const hfs_volume *volume, uint32_t id)
{
	for (size_t i = 0; i < volume->count; i++)
		if (volume->items[i].id == id)
			return &volume->items[i];
	return NULL;
}

bool FolderDisk_Build(FILE *image, const char *folder,
	char *message, size_t size)
{
	builder b = { .folder = folder, .message = message,
		.message_size = size };
	const char *base = strrchr(folder, '/');
	uint8_t name[HFS_NAME_MAX];
	uint8_t name_len;
	hfs_volume volume;
	char *copy = strdup(folder);
	bool ok = false;
	/*
		The Mac tells one disk from another by this.  A day in the past,
		so that a disk erased on the Mac cannot come out the same.
	*/
	uint32_t created = mac_time(time(NULL)) - 86400;

	if (created <= disk.created)
		created = disk.created + 1;
	base = base && base[1] ? base + 1 : "Shared";
	mac_name(base, NULL, 0, 1, name, &name_len, HFS_VOLUME_NAME_MAX);

	snprintf(message, size, "Not enough memory.");
	if (copy && scan(&b, "", HFS_ROOT_ID, 0)
		&& hfs_write(image, name, name_len, created, b.items,
			b.list.count, SPARE, message, size))
	{
		/* record what is on the disk, and check that it reads back */
		snprintf(message, size, "The disk could not be checked.");
		if (hfs_read(&volume, image)) {
			ok = volume.count == b.list.count;
			for (size_t i = 0; ok && i < b.list.count; i++) {
				entry *e = &b.list.entries[i];
				const hfs_item *item = find_item(&volume, e->id);

				ok = item != NULL;
				if (ok && !e->dir) {
					e->data_hash = e->rsrc_hash = HFS_HASH_START;
					ok = hfs_copy_fork(&volume, &item->data,
							NULL, &e->data_hash)
						&& hfs_copy_fork(&volume,
							&item->rsrc, NULL,
							&e->rsrc_hash);
				}
			}
			hfs_close(&volume);
		}
	}
	for (size_t i = 0; i < b.list.count; i++) {
		free((char *)b.items[i].data_path);
		free((char *)b.items[i].rsrc_path);
	}
	free(b.items);
	if (ok) {
		FolderDisk_Free();
		disk.folder = copy;
		disk.list = b.list;
		disk.created = created;
		message[0] = 0;
	} else {
		free_list(&b.list);
		free(copy);
	}
	return ok;
}

/*
 *  Copying back
 */

typedef struct {
	const hfs_item *item;
	const entry *was;	/* NULL if new on the Mac */
	int depth;
	bool ignored;
	uint64_t data_hash, rsrc_hash;
	char *rel;		/* where it ended up on the host */
} change;

static int by_depth(const void *a, const void *b)
{
	return ((const change *)a)->depth - ((const change *)b)->depth;
}

static bool is_name(const hfs_item *item, const char *name)
{
	return hfs_compare_names(item->name, item->name_len,
		(const uint8_t *)name, strlen(name)) == 0;
}

/* the Finder's own files are not for the host */
static bool finders_own(const hfs_item *item)
{
	if (item->parent != HFS_ROOT_ID)
		return false;
	if (item->dir)
		return is_name(item, "Trash") || is_name(item, "Temporary Items");
	return is_name(item, "Desktop") || is_name(item, "Desktop DB")
		|| is_name(item, "Desktop DF");
}

static bool same_place(const hfs_item *item, const entry *e)
{
	return item->parent == e->parent && item->name_len == e->name_len
		&& !memcmp(item->name, e->name, e->name_len);
}

/*
 *  Pairs each thing on the disk with what it was built from: untouched ones
 *  first, then by name (programs often save by replacing a file), then by
 *  ID (renamed or moved).
 */
static void match(change *changes, size_t count, bool *taken)
{
	for (int pass = 0; pass < 3; pass++)
		for (size_t i = 0; i < count; i++) {
			change *c = &changes[i];

			if (c->was || c->ignored)
				continue;
			for (size_t j = 0; j < disk.list.count; j++) {
				const entry *e = &disk.list.entries[j];

				if (taken[j] || e->dir != c->item->dir)
					continue;
				if (pass != 1 && e->id != c->item->id)
					continue;
				if (pass != 2 && !same_place(c->item, e))
					continue;
				c->was = e;
				taken[j] = true;
				break;
			}
		}
}

/* rel, or rel marked as the Mac's copy, whichever is free */
static char *free_name(const char *rel, bool mark)
{
	const char *slash = strrchr(rel, '/');
	const char *name = slash ? slash + 1 : rel;
	const char *dot = strrchr(name, '.');
	int stem = dot && dot != name ? (int)(dot - rel) : (int)strlen(rel);

	for (int n = mark ? 1 : 0; n < 1000; n++) {
		char number[16] = "";
		if (n > 1)
			snprintf(number, sizeof number, " %d", n);
		char *try = n ? format("%.*s (from Mac%s)%s", stem, rel,
			number, rel + stem) : strdup(rel);
		char *path = try ? join(disk.folder, try) : NULL;
		bool used = path && exists(path);

		free(path);
		if (!used)
			return try;
		free(try);
	}
	return NULL;
}

/* writes the forks and Finder information of an item to rel */
static bool store(const hfs_volume *volume, const change *c, const char *rel,
	bool content, bool info)
{
	places p;
	bool ok = get_places(&p, disk.folder, rel);

	if (!ok)
		return false;
	if (content) {
		if (c->item->rsrc.size)
			ok = save(p.rsrc, volume, &c->item->rsrc, NULL, 0);
		else
			ok = unlink(p.rsrc) == 0 || errno == ENOENT;
		ok = ok && save(p.data, volume, &c->item->data, NULL, 0);
	}
	if (ok && info)
		ok = save(p.finf, NULL, NULL, c->item->finfo, 32);
	free_places(&p);
	return ok;
}

/* whether rel already holds just what the Mac has */
static bool holds(const char *rel, const change *c)
{
	places p;

	if (!get_places(&p, disk.folder, rel))
		return false;
	stamp data = stamp_of(p.data);
	stamp rsrc = stamp_of(p.rsrc);
	bool same = data.size == (off_t)c->item->data.size
		&& (rsrc.size < 0 ? 0 : rsrc.size) == (off_t)c->item->rsrc.size
		&& hash_file(p.data) == c->data_hash
		&& hash_file(p.rsrc) == c->rsrc_hash;
	free_places(&p);
	return same;
}

typedef struct {
	int failed, conflicts, saved;
} outcome;

/* brings one item of the volume to the host, and notes how it now stands */
static void apply(const hfs_volume *volume, change *c, const char *parent_rel,
	const char *staged, bool clean, entry *now, outcome *out)
{
	const hfs_item *item = c->item;
	const entry *was = c->was;
	char host[3 * HFS_NAME_MAX + 1];
	bool renamed = was && (item->name_len != was->name_len
		|| memcmp(item->name, was->name, was->name_len));
	const char *base = NULL;

	to_host(item->name, item->name_len, host);
	if (was && !renamed) {
		const char *slash = strrchr(was->rel, '/');
		base = slash ? slash + 1 : was->rel;
	}
	char *rel = join(parent_rel, base ? base : host);
	if (!rel) {
		out->failed++;
		return;
	}
	char *path = join(disk.folder, rel);
	if (!path) {
		free(rel);
		out->failed++;
		return;
	}

	/* moved or renamed on the Mac: put it where it now belongs */
	bool arrived = false, unmoved = false;
	bool stored_content = true, stored_info = true;
	if (staged) {
		char *to = free_name(rel, false);

		if (to && move_item(staged, "item", disk.folder, to)) {
			free(rel);
			free(path);
			rel = to;
			path = join(disk.folder, rel);
			arrived = true;
		} else {
			free(to);
			out->failed++;
			unmoved = true;
			move_item(staged, "item", disk.folder, was->rel);
		}
	} else if (clean && was && !same_place(item, was)) {
		/* could not be staged; counted then */
		char *old = join(disk.folder, was->rel);

		unmoved = old && exists(old);
		free(old);
	}
	/* stay under the old name, so that the move is tried again */
	if (unmoved) {
		free(rel);
		free(path);
		rel = strdup(was->rel);
		path = rel ? join(disk.folder, rel) : NULL;
	}
	if (!path) {
		free(rel);
		out->failed++;
		return;
	}

	bool content = !item->dir && (!was || c->data_hash != was->data_hash
		|| c->rsrc_hash != was->rsrc_hash);
	uint8_t plain[32];
	default_finfo(host, item->dir, plain);
	bool info = was ? !same_finfo(item->finfo, was->finfo, item->dir)
		: !same_finfo(item->finfo, plain, item->dir);
	bool was_kept = true;	/* the host side is as it was left */

	if (was && !item->dir && (arrived || !staged)) {
		places p;

		if (get_places(&p, disk.folder, rel)) {
			was_kept = unchanged(p.data, &was->data, was->data_hash)
				&& unchanged(p.rsrc, &was->rsrc, was->rsrc_hash);
			/* gone from the host: nothing there to conflict with */
			if (!exists(p.data))
				was_kept = true;
			free_places(&p);
		}
	}

	char *target = NULL;
	if (item->dir) {
		struct stat st;
		bool present = stat(path, &st) == 0;

		/* a folder removed on the host stays removed */
		if (!was && !(present && S_ISDIR(st.st_mode))) {
			if (present)
				target = free_name(rel, true);
			char *made = join(disk.folder, target ? target : rel);
			if (made)
				make_parents(made);
			present = made && mkdir(made, 0777) == 0;
			if (!present) {
				out->failed++;
				stored_content = false;
			}
			free(made);
		}
		if (info && present && (clean || !was)
			&& !store(volume, c, target ? target : rel, false, true))
		{
			out->failed++;
			stored_info = false;
		}
	} else if (content || info) {
		bool present = exists(path);

		if (content && present && holds(rel, c)) {
			content = false;
		} else if (content && (!clean || !was_kept
			|| (!was && present)))
		{
			target = free_name(rel, true);
			if (!target) {
				out->failed++;
				stored_content = false;
			} else if (clean)
				out->conflicts++;
			else
				out->saved++;
		}
		/* a file removed on the host comes back only if changed */
		if (content || (info && clean && exists(path))) {
			const char *to = target ? target : rel;

			if ((target || !content || clean || !present)
				&& !store(volume, c, to, content,
					info || target != NULL))
			{
				out->failed++;
				stored_content = !content;
				stored_info = false;
			}
		}
	}
	if (target) {
		free(rel);
		rel = target;
	}
	free(path);
	c->rel = rel;
	/* something new which did not arrive is still new next time */
	if (!was && (!stored_content || (item->dir && !stored_info)))
		return;

	now->id = item->id;
	now->parent = item->parent;
	now->dir = item->dir;
	now->name_len = item->name_len;
	memcpy(now->name, item->name, item->name_len);
	memcpy(now->finfo, item->finfo, 32);
	now->rel = strdup(rel);
	if (was && unmoved) {
		now->parent = was->parent;
		now->name_len = was->name_len;
		memcpy(now->name, was->name, was->name_len);
	}
	if (was && !stored_info)
		memcpy(now->finfo, was->finfo, 32);
	if (was && (!stored_content || (!content && !was_kept))) {
		/* not stored, or changed on the host only: still differs */
		now->data_hash = was->data_hash;
		now->rsrc_hash = was->rsrc_hash;
		now->data = was->data;
		now->rsrc = was->rsrc;
	} else if (!item->dir) {
		places p;

		now->data_hash = c->data_hash;
		now->rsrc_hash = c->rsrc_hash;
		if (get_places(&p, disk.folder, rel)) {
			now->data = stamp_of(p.data);
			now->rsrc = stamp_of(p.rsrc);
			free_places(&p);
		}
	}
}

static int depth_of(const hfs_volume *volume, const hfs_item *item,
	bool *ignored)
{
	int depth = 0;

	*ignored = false;
	while (item && depth <= MAX_DEPTH) {
		if (finders_own(item))
			*ignored = true;
		if (item->parent == HFS_ROOT_ID)
			return depth;
		item = find_item(volume, item->parent);
		depth++;
	}
	*ignored = true;	/* not attached to the disk */
	return depth;
}

static void timestamp(char *out, size_t size)
{
	time_t t = time(NULL);
	struct tm local;

	localtime_r(&t, &local);
	strftime(out, size, "%Y-%m-%d %H.%M.%S", &local);
}

typedef struct {
	char *folder;		/* the entry's place before staging */
	bool moved;
} staging;

/*
 *  Moves away what the Mac deleted (to the trash) or renamed (to a staging
 *  area, to be put back under its new name), children before parents.
 */
static void take_away(const change *changes, size_t count, const bool *taken,
	char **staged, bool *stuck, outcome *out)
{
	char when[32];
	timestamp(when, sizeof when);
	char *trash = format("%s/.macos/trash/%s", disk.folder, when);

	/* the list was scanned parents first */
	for (size_t j = disk.list.count; j-- > 0; ) {
		const entry *e = &disk.list.entries[j];
		const change *c = NULL;
		places p;

		for (size_t i = 0; taken[j] && i < count; i++)
			if (changes[i].was == e)
				c = &changes[i];
		if (c && same_place(c->item, e))
			continue;
		if (!get_places(&p, disk.folder, e->rel)) {
			out->failed++;
			continue;
		}
		if (!exists(p.data)) {
			/* already gone */
		} else if (c) {
			staged[j] = format("%s/.macos/staging/%zu",
				disk.folder, j);
			if (!staged[j] || !move_item(disk.folder, e->rel,
				staged[j], "item"))
			{
				out->failed++;
				free(staged[j]);
				staged[j] = NULL;
			}
		} else if (e->dir) {
			remove_folder(disk.folder, e->rel);
		} else if (unchanged(p.data, &e->data, e->data_hash)
			&& unchanged(p.rsrc, &e->rsrc, e->rsrc_hash))
		{
			if (!trash || !move_item(disk.folder, e->rel, trash,
				e->rel))
			{
				out->failed++;
				stuck[j] = true;
			}
		}
		free_places(&p);
	}
	free(trash);
}

static void remove_staging(size_t index)
{
	static const char *const inside[] = { ".macos/meta/.finf",
		".macos/meta/.rsrc", ".macos/meta", ".macos", "" };
	char *path;

	for (size_t i = 0; i < sizeof inside / sizeof *inside; i++) {
		path = format("%s/.macos/staging/%zu/%s", disk.folder, index,
			inside[i]);
		if (path)
			rmdir(path);
		free(path);
	}
	path = format("%s/.macos/staging", disk.folder);
	if (path)
		rmdir(path);
	free(path);
}

static bool copy_image(FILE *image, const char *path)
{
	uint8_t buffer[16384];
	size_t n;
	FILE *f = fopen(path, "wbx");

	if (!f)
		return false;
	rewind(image);
	bool ok = true;
	while (ok && (n = fread(buffer, 1, sizeof buffer, image)) > 0)
		ok = fwrite(buffer, 1, n, f) == n;
	ok = fclose(f) == 0 && ok && !ferror(image);
	if (!ok)
		unlink(path);
	return ok;
}

/* saves the whole disk in the folder, or failing that in the home folder */
static bool keep_image(FILE *image, char *saved, size_t size)
{
	char when[32];
	struct stat st;
	const char *home = getenv("HOME");

	timestamp(when, sizeof when);
	/* a folder that has gone is not made again */
	if (stat(disk.folder, &st) == 0 && S_ISDIR(st.st_mode)) {
		snprintf(saved, size, "%s/.macos/recovered %s.dsk",
			disk.folder, when);
		make_parents(saved);
		if (copy_image(image, saved))
			return true;
	}
	if (!home)
		return false;
	snprintf(saved, size, "%s/Naga68k recovered %s.dsk", home, when);
	return copy_image(image, saved);
}

bool FolderDisk_Sync(FILE *image, bool clean, char *message, size_t size)
{
	hfs_volume volume;
	change *changes = NULL;
	entry_list list = { NULL, 0 };
	bool *taken = NULL;
	char **staged = NULL;
	bool *stuck = NULL;
	char saved[PATH_MAX];
	outcome out = { 0, 0, 0 };
	struct stat st;
	size_t before = disk.list.count;

	message[0] = 0;
	if (!disk.folder)
		return true;
	if (stat(disk.folder, &st) != 0 || !S_ISDIR(st.st_mode)
		|| !hfs_read(&volume, image))
		goto unreadable;
	if (volume.created != disk.created) {	/* erased */
		hfs_close(&volume);
		goto unreadable;
	}

	changes = calloc(volume.count + 1, sizeof *changes);
	list.entries = calloc(volume.count + disk.list.count + 1,
		sizeof *list.entries);
	taken = calloc(disk.list.count + 1, sizeof *taken);
	staged = calloc(disk.list.count + 1, sizeof *staged);
	stuck = calloc(disk.list.count + 1, sizeof *stuck);
	if (!changes || !list.entries || !taken || !staged || !stuck) {
		out.failed++;
		goto done;
	}

	/* read everything before touching the host */
	for (size_t i = 0; i < volume.count; i++) {
		change *c = &changes[i];

		c->item = &volume.items[i];
		c->depth = depth_of(&volume, c->item, &c->ignored);
		c->data_hash = c->rsrc_hash = HFS_HASH_START;
		if (!c->ignored && !c->item->dir
			&& (!hfs_copy_fork(&volume, &c->item->data, NULL,
					&c->data_hash)
				|| !hfs_copy_fork(&volume, &c->item->rsrc, NULL,
					&c->rsrc_hash)))
		{
			hfs_close(&volume);
			goto unreadable;
		}
	}
	qsort(changes, volume.count, sizeof *changes, by_depth);
	match(changes, volume.count, taken);
	if (clean)
		take_away(changes, volume.count, taken, staged, stuck, &out);

	for (size_t i = 0; i < volume.count; i++) {
		change *c = &changes[i];
		const char *parent = "";
		const char *from = NULL;

		if (c->ignored)
			continue;
		if (c->item->parent != HFS_ROOT_ID) {
			parent = NULL;
			for (size_t j = 0; j < i; j++)
				if (changes[j].item->id == c->item->parent)
					parent = changes[j].rel;
			if (!parent) {
				out.failed++;
				continue;
			}
		}
		if (c->was)
			from = staged[c->was - disk.list.entries];
		apply(&volume, c, parent, from, clean,
			&list.entries[list.count], &out);
		if (c->rel && list.entries[list.count].rel)
			list.count++;
	}
	for (size_t j = 0; j < before; j++)
		if (staged[j])
			remove_staging(j);
	/* still listed, so that deleting it is tried again */
	for (size_t j = 0; j < before; j++)
		if (stuck[j]) {
			list.entries[list.count] = disk.list.entries[j];
			list.entries[list.count].rel =
				strdup(disk.list.entries[j].rel);
			if (list.entries[list.count].rel)
				list.count++;
		}

	if (clean) {
		free_list(&disk.list);
		disk.list = list;
		list.entries = NULL;
		list.count = 0;
	}
done:
	if (out.failed) {
		bool kept = keep_image(image, saved, sizeof saved);

		snprintf(message, size, "Not everything could be copied back "
			"to %s.%s%s%s", disk.folder,
			kept ? "\n\nThe whole disk was saved as\n" : "",
			kept ? saved : "",
			clean ? "\n\nUnless you are shutting down, fix the "
				"folder and eject the disk again." : "");
	} else if (out.conflicts) {
		snprintf(message, size, "%d file(s) changed both here and on "
			"the Mac.  The Mac's copies are in %s, marked "
			"\"(from Mac)\".", out.conflicts, disk.folder);
	} else if (out.saved) {
		snprintf(message, size, "The Mac did not eject the shared disk."
			"  %d changed file(s) were saved in %s, marked "
			"\"(from Mac)\".", out.saved, disk.folder);
	}
	if (changes)
		for (size_t i = 0; i < volume.count; i++)
			free(changes[i].rel);
	free(changes);
	free_list(&list);
	free(taken);
	if (staged)
		for (size_t j = 0; j < before; j++)
			free(staged[j]);
	free(staged);
	free(stuck);
	hfs_close(&volume);
	return !out.failed;

unreadable:
	free(changes);
	free(list.entries);
	free(taken);
	free(staged);
	free(stuck);
	bool there = stat(disk.folder, &st) == 0 && S_ISDIR(st.st_mode);
	bool kept = keep_image(image, saved, sizeof saved);
	snprintf(message, size, "%s %s %s.%s%s",
		there ? "The shared disk could not be read, so"
			: "The shared folder",
		disk.folder, there ? "was left alone" : "could not be updated",
		kept ? "\n\nThe disk was saved as\n" : "",
		kept ? saved : "");
	return there && kept;
}
