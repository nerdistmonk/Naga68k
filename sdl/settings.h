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
int Settings_Speed(void);		/* 0 (128K) to 6 (unlimited) */
void Settings_Video(video_options *options);
int Settings_FullScreen(void);
int Settings_Sound(void);

#ifdef __cplusplus
}
#endif

#endif
