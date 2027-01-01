/*
 *  gamepad_config.h - gamepad settings, shared by gamepad.cpp and the
 *  settings window
 */

#ifndef GAMEPAD_CONFIG_H
#define GAMEPAD_CONFIG_H

#include <string>
#include <vector>
#include "gamepad.h"

#define GAMEPAD_CONTROL_COUNT 36
#define GAMEPAD_NO_KEY -1
#define GAMEPAD_MOUSE_BUTTON 128	/* binding: the mouse button */
#define GAMEPAD_CONTROL_CLICK 129	/* binding: Control-click */

/* controls that move the pointer; their bindings are not used */
enum {
	GAMEPAD_POINTER_NONE,
	GAMEPAD_POINTER_LEFT_STICK,
	GAMEPAD_POINTER_RIGHT_STICK,
	GAMEPAD_POINTER_DPAD,
	GAMEPAD_POINTER_COUNT
};

struct gamepad_control_t {
	const char *id;		/* name in the settings file */
	const char *label;	/* name in the settings window */
	int button;		/* SDL_GamepadButton, or -1 for axis controls */
	int axis;		/* SDL_GamepadAxis, or -1 for button controls */
	int direction;		/* axis controls: -1 or +1, the side of the axis */
	int default_key;	/* used by controllers with no saved bindings */
};

extern const gamepad_control_t gamepad_controls[GAMEPAD_CONTROL_COUNT];

struct gamepad_settings_t {
	int pointer = GAMEPAD_POINTER_NONE;
	bool joystick = false;		/* pointer mode */
	int speed = 600;		/* pixels per second, mouse mode */
	std::string database;		/* controller database, or empty */
	/* "<guid> <control id> <code>", saved per controller */
	std::vector<std::string> bindings;
};

extern gamepad_settings_t gamepad_settings;

/* a controller with saved bindings has exactly those, any other the defaults */
void gamepad_get_bindings(const char *guid, int codes[GAMEPAD_CONTROL_COUNT]);
void gamepad_set_bindings(const char *guid,
	const int codes[GAMEPAD_CONTROL_COUNT]);

/* whether control is one of the pointer source's controls */
bool gamepad_moves_pointer(int control, int source);

#endif
