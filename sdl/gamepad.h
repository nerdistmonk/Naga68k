/*
 *  gamepad.h - gamepads as the Mac's keyboard and mouse
 */

#ifndef GAMEPAD_H
#define GAMEPAD_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* how the emulator takes gamepad input */
typedef struct {
	/* code is an ADB keycode, as in a keycode file */
	void (*key)(int code, bool down);
	void (*button)(bool down);	/* the mouse button */
	/* the Mac's pointer, in Mac screen pixels */
	void (*get_pointer)(int *h, int *v);
	void (*set_pointer)(int h, int v);
} gamepad_mac;

/* the settings file; config_dir may hold a gamecontrollerdb.txt */
void Gamepad_SetConfigDir(const char *config_dir);
bool Gamepad_LoadSetting(const char *key, const char *value);
void Gamepad_SaveSettings(FILE *f);

/* the Gamepad part of the settings window's Input tab */
void Gamepad_LoadDatabase(void);
void Gamepad_DrawSettings(void);

/* while the Mac runs; width and height are the Mac screen's */
void Gamepad_Open(const gamepad_mac *mac, int width, int height);
void Gamepad_Event(const SDL_Event *event);
void Gamepad_ReleaseAll(void);
void Gamepad_Tick(void);	/* moves the pointer, 60 times a second */

#ifdef __cplusplus
}
#endif

#endif
