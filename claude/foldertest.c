/*
 * Drives the shared folder disk without the emulator, changing the disk the
 * way a Mac would by means of hfsutils.  See foldertest.sh.
 *
 *   foldertest <folder> <image> <clean 0|1> <command that changes the image>
 *
 * builds the disk into <image>, runs the command, then copies back.
 */
#include <stdio.h>
#include <stdlib.h>

#include "folderdisk.h"

int main(int argc, char **argv)
{
	char message[1024];

	if (argc != 5)
		return 2;
	FILE *image = fopen(argv[2], "w+b");
	if (!image)
		return 2;
	if (!FolderDisk_Build(image, argv[1], message, sizeof message)) {
		printf("build: %s\n", message);
		fclose(image);
		FolderDisk_Free();
		return 1;
	}
	fflush(image);
	if (system(argv[4]) != 0)
		printf("command failed\n");
	FolderDisk_Sync(image, atoi(argv[3]) != 0, message, sizeof message);
	if (message[0])
		printf("message: %s\n", message);
	/* with nothing changed since, a second pass must do nothing */
	if (atoi(argv[3]) != 0) {
		FolderDisk_Sync(image, true, message, sizeof message);
		if (message[0])
			printf("second pass: %s\n", message);
	}
	fclose(image);
	FolderDisk_Free();
	return 0;
}
