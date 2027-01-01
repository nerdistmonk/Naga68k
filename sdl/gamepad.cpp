/*
 *  gamepad.cpp - gamepads as the Mac's keyboard and mouse, as in basilisk68k
 *
 *  A pressed control holds its bound Mac key (or the mouse button, or a
 *  Control-click) until released. Several controls can share one key, so a
 *  key goes up only when the last control holding it is released.
 *
 *  The pointer source (a stick or the D-pad) moves the Mac's pointer instead
 *  of sending its bindings. In mouse mode it moves the pointer at a speed
 *  (pixels per second at full deflection; the D-pad speeds up while held); in
 *  joystick mode its position is the pointer's position on the screen, centre
 *  to edge. Joystick mode moves the pointer only when the source moves, so the
 *  real mouse still works while it rests.
 */

#include <algorithm>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "gamepad_config.h"

#define DATABASE_FILE_NAME "/gamecontrollerdb.txt"

/* stick and trigger deflection counted as pressed: half of the 16-bit range */
#define AXIS_THRESHOLD 16384

#define ADB_CONTROL 54

/* the D-pad sends the arrow keys, the face buttons Space, Return, Z and X */
const gamepad_control_t gamepad_controls[] = {
	{ "south", "Bottom face button (A)", SDL_GAMEPAD_BUTTON_SOUTH, -1, 0, 49 },
	{ "east", "Right face button (B)", SDL_GAMEPAD_BUTTON_EAST, -1, 0, 36 },
	{ "west", "Left face button (X)", SDL_GAMEPAD_BUTTON_WEST, -1, 0, 6 },
	{ "north", "Top face button (Y)", SDL_GAMEPAD_BUTTON_NORTH, -1, 0, 7 },
	{ "back", "Back / Select", SDL_GAMEPAD_BUTTON_BACK, -1, 0, GAMEPAD_NO_KEY },
	{ "guide", "Guide", SDL_GAMEPAD_BUTTON_GUIDE, -1, 0, GAMEPAD_NO_KEY },
	{ "start", "Start", SDL_GAMEPAD_BUTTON_START, -1, 0, GAMEPAD_NO_KEY },
	{ "lstick", "Left stick button", SDL_GAMEPAD_BUTTON_LEFT_STICK, -1, 0, GAMEPAD_NO_KEY },
	{ "rstick", "Right stick button", SDL_GAMEPAD_BUTTON_RIGHT_STICK, -1, 0, GAMEPAD_NO_KEY },
	{ "lshoulder", "Left shoulder", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, -1, 0, GAMEPAD_NO_KEY },
	{ "rshoulder", "Right shoulder", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, -1, 0, GAMEPAD_NO_KEY },
	{ "dpup", "D-pad up", SDL_GAMEPAD_BUTTON_DPAD_UP, -1, 0, 62 },
	{ "dpdown", "D-pad down", SDL_GAMEPAD_BUTTON_DPAD_DOWN, -1, 0, 61 },
	{ "dpleft", "D-pad left", SDL_GAMEPAD_BUTTON_DPAD_LEFT, -1, 0, 59 },
	{ "dpright", "D-pad right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT, -1, 0, 60 },
	{ "misc1", "Misc 1", SDL_GAMEPAD_BUTTON_MISC1, -1, 0, GAMEPAD_NO_KEY },
	{ "rpaddle1", "Right paddle 1", SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, -1, 0, GAMEPAD_NO_KEY },
	{ "lpaddle1", "Left paddle 1", SDL_GAMEPAD_BUTTON_LEFT_PADDLE1, -1, 0, GAMEPAD_NO_KEY },
	{ "rpaddle2", "Right paddle 2", SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, -1, 0, GAMEPAD_NO_KEY },
	{ "lpaddle2", "Left paddle 2", SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, -1, 0, GAMEPAD_NO_KEY },
	{ "touchpad", "Touchpad", SDL_GAMEPAD_BUTTON_TOUCHPAD, -1, 0, GAMEPAD_NO_KEY },
	{ "misc2", "Misc 2", SDL_GAMEPAD_BUTTON_MISC2, -1, 0, GAMEPAD_NO_KEY },
	{ "misc3", "Misc 3", SDL_GAMEPAD_BUTTON_MISC3, -1, 0, GAMEPAD_NO_KEY },
	{ "misc4", "Misc 4", SDL_GAMEPAD_BUTTON_MISC4, -1, 0, GAMEPAD_NO_KEY },
	{ "misc5", "Misc 5", SDL_GAMEPAD_BUTTON_MISC5, -1, 0, GAMEPAD_NO_KEY },
	{ "misc6", "Misc 6", SDL_GAMEPAD_BUTTON_MISC6, -1, 0, GAMEPAD_NO_KEY },
	{ "leftx_neg", "Left stick left", -1, SDL_GAMEPAD_AXIS_LEFTX, -1, GAMEPAD_NO_KEY },
	{ "leftx_pos", "Left stick right", -1, SDL_GAMEPAD_AXIS_LEFTX, 1, GAMEPAD_NO_KEY },
	{ "lefty_neg", "Left stick up", -1, SDL_GAMEPAD_AXIS_LEFTY, -1, GAMEPAD_NO_KEY },
	{ "lefty_pos", "Left stick down", -1, SDL_GAMEPAD_AXIS_LEFTY, 1, GAMEPAD_NO_KEY },
	{ "rightx_neg", "Right stick left", -1, SDL_GAMEPAD_AXIS_RIGHTX, -1, GAMEPAD_NO_KEY },
	{ "rightx_pos", "Right stick right", -1, SDL_GAMEPAD_AXIS_RIGHTX, 1, GAMEPAD_NO_KEY },
	{ "righty_neg", "Right stick up", -1, SDL_GAMEPAD_AXIS_RIGHTY, -1, GAMEPAD_NO_KEY },
	{ "righty_pos", "Right stick down", -1, SDL_GAMEPAD_AXIS_RIGHTY, 1, GAMEPAD_NO_KEY },
	{ "ltrigger", "Left trigger", -1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1, GAMEPAD_NO_KEY },
	{ "rtrigger", "Right trigger", -1, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1, GAMEPAD_NO_KEY },
};
static_assert(sizeof gamepad_controls / sizeof gamepad_controls[0]
	== GAMEPAD_CONTROL_COUNT, "gamepad_controls must list every control");

gamepad_settings_t gamepad_settings;

static const char *const pointer_ids[GAMEPAD_POINTER_COUNT] = {
	"none", "leftstick", "rightstick", "dpad"
};

static std::string config_dir;

/*
 *  Settings
 */

void Gamepad_SetConfigDir(const char *dir)
{
	config_dir = dir;
}

bool Gamepad_LoadSetting(const char *key, const char *value)
{
	if (!strcmp(key, "gamepad")) {
		gamepad_settings.bindings.push_back(value);
	} else if (!strcmp(key, "gamepadpointer")) {
		for (int i = 0; i < GAMEPAD_POINTER_COUNT; i++)
			if (!strcmp(value, pointer_ids[i]))
				gamepad_settings.pointer = i;
	} else if (!strcmp(key, "gamepadpointermode")) {
		gamepad_settings.joystick = !strcmp(value, "joystick");
	} else if (!strcmp(key, "gamepadpointerspeed")) {
		gamepad_settings.speed = std::max(50, std::min(5000, atoi(value)));
	} else if (!strcmp(key, "gamecontrollerdb")) {
		gamepad_settings.database = value;
	} else {
		return false;
	}
	return true;
}

void Gamepad_SaveSettings(FILE *f)
{
	fprintf(f, "gamepadpointer %s\ngamepadpointermode %s\n"
		"gamepadpointerspeed %d\n", pointer_ids[gamepad_settings.pointer],
		gamepad_settings.joystick ? "joystick" : "mouse",
		gamepad_settings.speed);
	if (!gamepad_settings.database.empty())
		fprintf(f, "gamecontrollerdb %s\n", gamepad_settings.database.c_str());
	for (const std::string &entry : gamepad_settings.bindings)
		fprintf(f, "gamepad %s\n", entry.c_str());
}

static int find_control(const char *id)
{
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
		if (!strcmp(gamepad_controls[c].id, id))
			return c;
	return -1;
}

/* false unless the entry belongs to the controller with this GUID */
static bool entry_for_guid(const std::string &entry, const char *guid,
	int *control, int *code)
{
	char entry_guid[64], id[64];
	if (sscanf(entry.c_str(), "%63s %63s %d", entry_guid, id, code) != 3
		|| strcmp(entry_guid, guid) != 0)
	{
		return false;
	}
	*control = find_control(id);
	return true;
}

void gamepad_get_bindings(const char *guid, int codes[GAMEPAD_CONTROL_COUNT])
{
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
		codes[c] = gamepad_controls[c].default_key;

	bool saved = false;
	for (const std::string &entry : gamepad_settings.bindings) {
		int control, code;
		if (!entry_for_guid(entry, guid, &control, &code))
			continue;
		if (!saved) {
			/* saved entries replace the defaults */
			saved = true;
			for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
				codes[c] = GAMEPAD_NO_KEY;
		}
		if (control >= 0 && code >= 0 && code <= GAMEPAD_CONTROL_CLICK)
			codes[control] = code;
	}
}

void gamepad_set_bindings(const char *guid,
	const int codes[GAMEPAD_CONTROL_COUNT])
{
	std::vector<std::string> &list = gamepad_settings.bindings;
	list.erase(std::remove_if(list.begin(), list.end(),
		[guid](const std::string &entry) {
			int control, code;
			return entry_for_guid(entry, guid, &control, &code);
		}), list.end());

	char entry[128];
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++) {
		snprintf(entry, sizeof entry, "%s %s %d", guid,
			gamepad_controls[c].id, codes[c]);
		list.push_back(entry);
	}
}

bool gamepad_moves_pointer(int control, int source)
{
	const gamepad_control_t &c = gamepad_controls[control];
	switch (source) {
		case GAMEPAD_POINTER_LEFT_STICK:
			return c.axis == SDL_GAMEPAD_AXIS_LEFTX
				|| c.axis == SDL_GAMEPAD_AXIS_LEFTY;
		case GAMEPAD_POINTER_RIGHT_STICK:
			return c.axis == SDL_GAMEPAD_AXIS_RIGHTX
				|| c.axis == SDL_GAMEPAD_AXIS_RIGHTY;
		case GAMEPAD_POINTER_DPAD:
			return c.button >= SDL_GAMEPAD_BUTTON_DPAD_UP
				&& c.button <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
		default:
			return false;
	}
}

static std::string executable_dir(void)
{
	char path[PATH_MAX];
	ssize_t n = readlink("/proc/self/exe", path, sizeof path - 1);
	if (n <= 0)
		return "";
	path[n] = 0;
	char *slash = strrchr(path, '/');
	if (!slash)
		return "";
	*slash = 0;
	return path;
}

static bool add_database(const std::string &path)
{
	return SDL_AddGamepadMappingsFromFile(path.c_str()) >= 0;
}

void Gamepad_LoadDatabase(void)
{
	SDL_ReloadGamepadMappings();	/* back to SDL's own before adding a file */

	if (!gamepad_settings.database.empty()) {
		if (add_database(gamepad_settings.database))
			return;
		fprintf(stderr, "Cannot read the controller database %s\n",
			gamepad_settings.database.c_str());
	}
	if (!config_dir.empty() && add_database(config_dir + DATABASE_FILE_NAME))
		return;
	std::string exe_dir = executable_dir();
	if (!exe_dir.empty())
		add_database(exe_dir + DATABASE_FILE_NAME);
}

/*
 *  While the Mac runs
 */

namespace {

struct pad_t {
	SDL_JoystickID id;
	SDL_Gamepad *pad;
	int codes[GAMEPAD_CONTROL_COUNT];
	uint64_t held;		/* bit n is set while control n is pressed */
};

std::vector<pad_t> pads;
int key_holds[128];		/* pressed controls holding each Mac key */
int click_holds;		/* ... the mouse button */

const gamepad_mac *mac;
int screen_width, screen_height;

/* mouse mode: movement under a pixel, time of the last tick, and when the
 * D-pad was pressed (0: not pressed) */
double frac_x, frac_y;
uint64_t last_tick_ns;
uint64_t dpad_since_ns;

/* joystick mode: the source's last position, once known */
bool joy_known;
double joy_x, joy_y;

const int DEAD_ZONE = 6554;	/* mouse mode: 20% of the range does nothing */
const int JOY_DEAD_ZONE = 2000;	/* just enough to keep a centred stick still */

pad_t *find_pad(SDL_JoystickID id)
{
	for (pad_t &p : pads)
		if (p.id == id)
			return &p;
	return NULL;
}

void hold_key(int code, bool down)
{
	if (down) {
		if (key_holds[code]++ == 0)
			mac->key(code, true);
	} else if (--key_holds[code] == 0) {
		mac->key(code, false);
	}
}

void hold_click(bool down)
{
	if (down) {
		if (click_holds++ == 0)
			mac->button(true);
	} else if (--click_holds == 0) {
		mac->button(false);
	}
}

void press(pad_t &pad, int control, bool down)
{
	uint64_t bit = (uint64_t)1 << control;
	if (down == ((pad.held & bit) != 0))
		return;
	pad.held ^= bit;

	int code = pad.codes[control];
	if (code == GAMEPAD_NO_KEY
		|| gamepad_moves_pointer(control, gamepad_settings.pointer))
	{
		return;
	}
	if (code == GAMEPAD_MOUSE_BUTTON) {
		hold_click(down);
	} else if (code == GAMEPAD_CONTROL_CLICK) {
		/* Control goes down before the button and up after it */
		if (down) {
			hold_key(ADB_CONTROL, true);
			hold_click(true);
		} else {
			hold_click(false);
			hold_key(ADB_CONTROL, false);
		}
	} else {
		hold_key(code, down);
	}
}

void release_pad(pad_t &pad)
{
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
		press(pad, c, false);
}

void add_pad(SDL_JoystickID id)
{
	if (find_pad(id))
		return;
	SDL_Gamepad *sdl_pad = SDL_OpenGamepad(id);
	if (!sdl_pad) {
		fprintf(stderr, "Cannot open a gamepad: %s\n", SDL_GetError());
		return;
	}

	char guid[64];
	SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), guid, sizeof guid);
	pad_t pad;
	pad.id = id;
	pad.pad = sdl_pad;
	pad.held = 0;
	gamepad_get_bindings(guid, pad.codes);
	pads.push_back(pad);
}

void remove_pad(SDL_JoystickID id)
{
	for (size_t i = 0; i < pads.size(); i++) {
		if (pads[i].id != id)
			continue;
		release_pad(pads[i]);
		SDL_CloseGamepad(pads[i].pad);
		pads.erase(pads.begin() + (long)i);
		return;
	}
}

/* the source's deflection on one pad, -1 to 1 each way */
void source_position(SDL_Gamepad *pad, double &x, double &y, int dead_zone)
{
	if (gamepad_settings.pointer == GAMEPAD_POINTER_DPAD) {
		x = (int)SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)
			- (int)SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
		y = (int)SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN)
			- (int)SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
		return;
	}
	bool left = gamepad_settings.pointer == GAMEPAD_POINTER_LEFT_STICK;
	int raw[2] = {
		SDL_GetGamepadAxis(pad,
			left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX),
		SDL_GetGamepadAxis(pad,
			left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY)
	};
	double v[2];
	for (int i = 0; i < 2; i++) {
		int a = abs(raw[i]);
		v[i] = 0;
		if (a > dead_zone) {
			v[i] = std::min(1.0, (double)(a - dead_zone) / (32767 - dead_zone));
			if (raw[i] < 0)
				v[i] = -v[i];
		}
	}
	x = v[0];
	y = v[1];
}

double clamp1(double v)
{
	return std::max(-1.0, std::min(1.0, v));
}

void move_pointer_by(int dx, int dy)
{
	int x, y;
	mac->get_pointer(&x, &y);
	x = std::max(0, std::min(screen_width - 1, x + dx));
	y = std::max(0, std::min(screen_height - 1, y + dy));
	mac->set_pointer(x, y);
}

void tick_mouse(double dt)
{
	double vx = 0, vy = 0;
	bool dpad = false;
	for (pad_t &p : pads) {
		double x, y;
		source_position(p.pad, x, y, DEAD_ZONE);
		if (gamepad_settings.pointer == GAMEPAD_POINTER_DPAD) {
			dpad |= x != 0 || y != 0;
		} else {
			/* squared, for fine control near the centre */
			x *= fabs(x);
			y *= fabs(y);
		}
		vx += x;
		vy += y;
	}
	if (gamepad_settings.pointer == GAMEPAD_POINTER_DPAD) {
		/* from a quarter to full speed over the first second held */
		uint64_t now = SDL_GetTicksNS();
		if (!dpad)
			dpad_since_ns = 0;
		else if (dpad_since_ns == 0)
			dpad_since_ns = now;
		double held = dpad ? (double)(now - dpad_since_ns) / 1e9 : 0;
		double ramp = 0.25 + 0.75 * std::min(1.0, held);
		vx *= ramp;
		vy *= ramp;
	}
	vx = clamp1(vx);
	vy = clamp1(vy);
	if (vx == 0 && vy == 0) {
		frac_x = frac_y = 0;
		return;
	}
	frac_x += vx * gamepad_settings.speed * dt;
	frac_y += vy * gamepad_settings.speed * dt;
	int dx = (int)frac_x, dy = (int)frac_y;
	frac_x -= dx;
	frac_y -= dy;
	if (dx != 0 || dy != 0)
		move_pointer_by(dx, dy);
}

void tick_joystick(void)
{
	double nx = 0, ny = 0;
	for (pad_t &p : pads) {
		double x, y;
		source_position(p.pad, x, y, JOY_DEAD_ZONE);
		nx += x;
		ny += y;
	}
	nx = clamp1(nx);
	ny = clamp1(ny);
	if (joy_known && nx == joy_x && ny == joy_y)
		return;
	bool first = !joy_known;
	joy_known = true;
	joy_x = nx;
	joy_y = ny;
	if (first)
		return;		/* where it rests at start-up is not a move */

	mac->set_pointer((int)lround((nx + 1) / 2 * (screen_width - 1)),
		(int)lround((ny + 1) / 2 * (screen_height - 1)));
}

} /* namespace */

void Gamepad_Open(const gamepad_mac *callbacks, int width, int height)
{
	mac = callbacks;
	screen_width = width;
	screen_height = height;
	Gamepad_LoadDatabase();

	int count = 0;
	SDL_JoystickID *ids = SDL_GetGamepads(&count);
	if (!ids)
		return;
	for (int i = 0; i < count; i++)
		add_pad(ids[i]);
	SDL_free(ids);
}

void Gamepad_Event(const SDL_Event *event)
{
	if (!mac)
		return;
	switch (event->type) {
		case SDL_EVENT_GAMEPAD_ADDED:
			add_pad(event->gdevice.which);
			break;
		case SDL_EVENT_GAMEPAD_REMOVED:
			remove_pad(event->gdevice.which);
			break;
		case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
		case SDL_EVENT_GAMEPAD_BUTTON_UP:
			if (pad_t *pad = find_pad(event->gbutton.which)) {
				for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
					if (gamepad_controls[c].button == event->gbutton.button)
						press(*pad, c, event->gbutton.down);
			}
			break;
		case SDL_EVENT_GAMEPAD_AXIS_MOTION:
			if (pad_t *pad = find_pad(event->gaxis.which)) {
				for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++) {
					const gamepad_control_t &ctl = gamepad_controls[c];
					if (ctl.axis == event->gaxis.axis) {
						press(*pad, c, ctl.direction < 0
							? event->gaxis.value < -AXIS_THRESHOLD
							: event->gaxis.value > AXIS_THRESHOLD);
					}
				}
			}
			break;
	}
}

void Gamepad_ReleaseAll(void)
{
	for (pad_t &pad : pads)
		release_pad(pad);
}

void Gamepad_Tick(void)
{
	uint64_t now = SDL_GetTicksNS();
	double dt = last_tick_ns ? (double)(now - last_tick_ns) / 1e9 : 0;
	last_tick_ns = now;
	dt = std::min(dt, 0.1);		/* don't jump after a pause */
	if (gamepad_settings.pointer == GAMEPAD_POINTER_NONE || pads.empty())
		return;
	if (gamepad_settings.joystick)
		tick_joystick();
	else
		tick_mouse(dt);
}
