/*
 * Drives the shared folder disk without the emulator, changing the disk the
 * way a Mac would by means of hfsutils.  See foldertest.sh.
 *
 *   foldertest <folder> <image> <clean 0|1> <command that changes the image>
 *
 * builds the disk into <image>, runs the command, then copies back.  A sixth
 * argument is a command to run before copying back a second time.
 */
#include <stdio.h>
#include <stdlib.h>

#include "folderdisk.h"

int main(int argc, char **argv)
{
	char message[1024];

	if (argc != 5 && argc != 6)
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
	if (!FolderDisk_Sync(image, atoi(argv[3]) != 0, message,
		sizeof message))
		printf("disk kept\n");
	if (message[0])
		printf("message: %s\n", message);
	if (argc == 6 && system(argv[5]) != 0)
		printf("command failed\n");
	/* with nothing changed since, a second pass must do nothing */
	if (atoi(argv[3]) != 0) {
		if (!FolderDisk_Sync(image, true, message, sizeof message))
			printf("second pass kept disk\n");
		if (message[0])
			printf("second pass: %s\n", message);
	}
	fclose(image);
	FolderDisk_Free();
	return 0;
}
