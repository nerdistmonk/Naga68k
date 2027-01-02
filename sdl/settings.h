/*
 *  settings.h - saved settings and the settings window shown before boot
 */

#ifndef SETTINGS_H
#define SETTINGS_H

#include "video.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 *  Loads the settings and, unless turned off, shows the window.
 *  Returns 0 if the user quit instead of starting the Mac.
 *
 *  Takes these off the command line:
 *    --gui       show the window even if it is turned off
 *    --no-gui    do not show it
 *    --speed N   1 to 7, as listed in the window
 */
int Settings_Run(int *argc, char **argv);

const char *Settings_ROM(void);		/* NULL if not set */
int Settings_DiskCount(void);		/* enabled disks, boot disk first */
const char *Settings_Disk(int i);
int Settings_DiskIsFloppy(int i);	/* the Mac may eject it */
int Settings_DiskIsLocked(int i);	/* the Mac may not write to it */
const char *Settings_SharedFolder(void);	/* NULL if not set */
typedef struct {
	bool swap_opt_cmd;
	bool never_grab;	/* never capture the mouse */
	int wheel_mode;		/* 0 Page Up/Down, 1 cursor up/down */
	int wheel_lines;	/* for mode 1; negative reverses the wheel */
	/* by SDL scancode, -1 where the built in mapping applies */
	const short *keycodes;
} input_options;

int Settings_Speed(void);		/* 0 (128K) to 6 (unlimited) */
const char *Settings_SpeedName(int speed);
int Settings_AutoSlow(void);		/* slow down while the Mac is idle */
void Settings_Input(input_options *options);
/* the Mac's settings memory, kept between runs */
void Settings_LoadPRAM(unsigned char *pram, int size);
void Settings_SavePRAM(const unsigned char *pram, int size);

/* port 0 is the modem port, 1 the printer port */
int Settings_PortIsFileWriter(int port);
int Settings_PortIsCups(int port);
const char *Settings_CupsPrinter(void);	/* "" for the default printer */
const char *Settings_FileWriterDir(void);

int Settings_RAM(void);			/* MB */
void Settings_Resolution(int *width, int *height);	/* of the Mac */
void Settings_Video(video_options *options);
int Settings_FullScreen(void);
int Settings_Sound(void);

#ifdef __cplusplus
}
#endif

#endif
