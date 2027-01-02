/*
 *  folderdisk.h - a folder on the host, shown to the Mac as a disk
 */

#ifndef FOLDERDISK_H
#define FOLDERDISK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/*
 *  Fills image with a Mac disk holding a copy of folder, and remembers what
 *  was put there.  On failure returns false and explains in message.
 */
bool FolderDisk_Build(FILE *image, const char *folder,
	char *message, size_t size);

/*
 *  Copies what the Mac changed on the disk back to the folder.  clean says
 *  the Mac ejected it; if not, nothing is renamed or removed and changed
 *  files are saved alongside.  message is set to something to tell the
 *  user, or to an empty string.  Returns false if the disk still holds
 *  changes the folder lacks, so must not be replaced; syncing again
 *  retries them.
 */
bool FolderDisk_Sync(FILE *image, bool clean, char *message, size_t size);

/* the creation date of the disk last built, which the Mac knows it by */
uint32_t FolderDisk_Created(void);

void FolderDisk_Free(void);

#endif
