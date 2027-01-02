/*
 *  settings.cpp - saved settings and the settings window shown before boot
 *
 *  The layout follows basilisk68k's preferences editor. Only settings that
 *  work in Naga68k are shown.
 */

#include "settings.h"
#include "filewriter.h"
#include "gamepad.h"
#include "imgui_app.h"
#include "imgui.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_DRIVES 6	/* NumDrives in the emulator */

struct volume_t {
	std::string path;
	bool on;
	bool boot;
	bool floppy;
	bool locked = false;	// write-protected floppy
};

static const char *const speed_names[] = {
	"Macintosh 128K", "Macintosh II", "Macintosh IIci",
	"Macintosh Llama (4x)", "Macintosh Cheetah (8x)",
	"Macintosh Lightning (16x)", "Unlimited"
};
#define NUM_SPEEDS ((int)(sizeof speed_names / sizeof speed_names[0]))

static std::vector<volume_t> volumes;
static std::vector<std::string> boot_order;
static std::vector<bool> boot_floppy;
static std::vector<bool> boot_locked;
static std::string rom;
static int speed = 1;
static bool full_screen = false;
static float scale_factor = 1.0f;
static bool integer_scaling = false;
static bool nearest = false;
static bool vsync = false;
static const char *const renderer_names[] = { "opengl", "software", "vulkan" };
static int renderer_choice = 0;
static bool sound = true;
static bool show_at_start = true;

static bool use_keycodes = false;
static std::string keycode_file;
static short keycodes[SDL_SCANCODE_COUNT];
static bool swap_opt_cmd = false;
static bool never_grab = false;
static int wheel_mode = 1;
static int wheel_lines = 3;
static bool auto_slow = true;

static const int resolutions[][2] = {
	{ 512, 342 }, { 512, 384 }, { 640, 360 }, { 640, 480 }, { 800, 600 },
	{ 960, 540 }, { 1024, 576 }, { 1024, 768 }, { 1152, 864 }, { 1280, 720 }
};
static const char *const resolution_names[] = {
	"512 x 342", "512 x 384", "640 x 360", "640 x 480", "800 x 600",
	"960 x 540", "1024 x 576", "1024 x 768", "1152 x 864", "1280 x 720"
};
static int resolution = 3;

static const int ram_sizes[] = { 1, 4, 8 };	/* MB */
static const char *const ram_names[] = { "1MB", "4MB", "8MB" };
static int ram_choice = 2;

static const char *const port_names[] = { "None", "FileWriter", "Print to CUPS" };
static int port_choice[2] = { 0, 0 };	/* modem, printer */
static std::string cups_printer;	/* "" for the default printer */
static std::string filewriter_dir;
static std::string shared_folder;	/* shown to the Mac as a disk */

/*
 *  A keycode file has one "<SDL scancode> <Mac keycode>" pair per line, as for
 *  basilisk68k. Returns false if it cannot be read.
 */
static bool load_keycodes(void)
{
	for (short &code : keycodes)
		code = -1;
	if (!use_keycodes || keycode_file.empty())
		return true;
	FILE *f = fopen(keycode_file.c_str(), "r");
	if (!f)
		return false;
	char line[256];
	while (fgets(line, sizeof line, f)) {
		int scancode, code;
		if (sscanf(line, "%d %d", &scancode, &code) == 2
			&& scancode >= 0 && scancode < SDL_SCANCODE_COUNT
			&& code >= 0 && code < 128)
		{
			keycodes[scancode] = (short)code;
		}
	}
	fclose(f);
	return true;
}

static int selected_volume = -1;
static bool start_requested = false;
static bool quit_requested = false;

/*
 *  The settings file: one "key value" pair per line
 */

static std::string settings_dir(void)
{
	const char *config = getenv("XDG_CONFIG_HOME");
	if (config && config[0] == '/')
		return std::string(config) + "/naga68k";
	const char *home = getenv("HOME");
	return std::string(home ? home : ".") + "/.config/naga68k";
}

static void load_settings(void)
{
	FILE *f = fopen((settings_dir() + "/settings").c_str(), "r");
	if (!f)
		return;
	char *line = NULL;
	size_t size = 0;
	while (getline(&line, &size, f) > 0) {
		line[strcspn(line, "\n")] = 0;
		char *value = strchr(line, ' ');
		if (!value)
			continue;
		*value++ = 0;
		if (!strcmp(line, "rom")) {
			rom = value;
		} else if (!strcmp(line, "speed")) {
			speed = std::max(0, std::min(NUM_SPEEDS - 1, atoi(value)));
		} else if (!strcmp(line, "fullscreen")) {
			full_screen = atoi(value) != 0;
		} else if (!strcmp(line, "scale")) {
			scale_factor = std::max(1.0f, std::min(4.0f, strtof(value, NULL)));
		} else if (!strcmp(line, "integerscaling")) {
			integer_scaling = atoi(value) != 0;
		} else if (!strcmp(line, "nearest")) {
			nearest = atoi(value) != 0;
		} else if (!strcmp(line, "vsync")) {
			vsync = atoi(value) != 0;
		} else if (!strcmp(line, "renderer")) {
			for (int i = 0; i < IM_ARRAYSIZE(renderer_names); i++)
				if (!strcmp(value, renderer_names[i]))
					renderer_choice = i;
		} else if (!strcmp(line, "sound")) {
			sound = atoi(value) != 0;
		} else if (!strcmp(line, "keycodes")) {
			use_keycodes = atoi(value) != 0;
		} else if (!strcmp(line, "keycodefile")) {
			keycode_file = value;
		} else if (!strcmp(line, "swapoptcmd")) {
			swap_opt_cmd = atoi(value) != 0;
		} else if (!strcmp(line, "nevergrab")) {
			never_grab = atoi(value) != 0;
		} else if (!strcmp(line, "wheelmode")) {
			wheel_mode = atoi(value) != 0;
		} else if (!strcmp(line, "wheellines")) {
			wheel_lines = std::max(-99, std::min(99, atoi(value)));
		} else if (!strcmp(line, "resolution")) {
			for (int i = 0; i < IM_ARRAYSIZE(resolutions); i++)
				if (!strcmp(value, resolution_names[i]))
					resolution = i;
		} else if (!strcmp(line, "ram")) {
			for (int i = 0; i < IM_ARRAYSIZE(ram_sizes); i++)
				if (atoi(value) == ram_sizes[i])
					ram_choice = i;
		} else if (!strcmp(line, "modemport")) {
			port_choice[0] = std::max(0, std::min(2, atoi(value)));
		} else if (!strcmp(line, "printerport")) {
			port_choice[1] = std::max(0, std::min(2, atoi(value)));
		} else if (!strcmp(line, "cupsprinter")) {
			cups_printer = value;
		} else if (!strcmp(line, "filewriterdir")) {
			filewriter_dir = value;
		} else if (!strcmp(line, "folder")) {
			shared_folder = value;
		} else if (!strcmp(line, "autoslow")) {
			auto_slow = atoi(value) != 0;
		} else if (!strcmp(line, "showsettings")) {
			show_at_start = atoi(value) != 0;
		} else if (!strcmp(line, "disk")) {
			/* disk <on><boot><floppy><locked> <path>, such as "disk 1010 /path";
			 * the last two digits were added later and may be missing */
			size_t n = strspn(value, "01");
			if (n >= 2 && n <= 4 && value[n] == ' ' && value[n + 1])
				volumes.push_back({ value + n + 1, value[0] == '1',
					value[1] == '1', n > 2 && value[2] == '1',
					n > 3 && value[3] == '1' });
		} else {
			Gamepad_LoadSetting(line, value);
		}
	}
	free(line);
	fclose(f);
}

static bool save_settings(void)
{
	std::string dir = settings_dir();
	std::string parent = dir.substr(0, dir.rfind('/'));
	mkdir(parent.c_str(), 0777);
	mkdir(dir.c_str(), 0777);

	std::string path = dir + "/settings";
	std::string temp = path + ".new";
	FILE *f = fopen(temp.c_str(), "w");
	if (!f)
		return false;
	if (!rom.empty())
		fprintf(f, "rom %s\n", rom.c_str());
	fprintf(f, "speed %d\nfullscreen %d\nsound %d\nshowsettings %d\n",
		speed, full_screen, sound, show_at_start);
	fprintf(f, "scale %g\nintegerscaling %d\nnearest %d\nvsync %d\nrenderer %s\n",
		(double)scale_factor, integer_scaling, nearest, vsync,
		renderer_names[renderer_choice]);
	fprintf(f, "keycodes %d\nswapoptcmd %d\nnevergrab %d\n"
		"wheelmode %d\nwheellines %d\nautoslow %d\n",
		use_keycodes, swap_opt_cmd, never_grab, wheel_mode, wheel_lines,
		auto_slow);
	fprintf(f, "resolution %s\n", resolution_names[resolution]);
	fprintf(f, "ram %d\n", ram_sizes[ram_choice]);
	fprintf(f, "modemport %d\nprinterport %d\n", port_choice[0], port_choice[1]);
	if (!filewriter_dir.empty())
		fprintf(f, "filewriterdir %s\n", filewriter_dir.c_str());
	if (!cups_printer.empty())
		fprintf(f, "cupsprinter %s\n", cups_printer.c_str());
	if (!shared_folder.empty())
		fprintf(f, "folder %s\n", shared_folder.c_str());
	if (!keycode_file.empty())
		fprintf(f, "keycodefile %s\n", keycode_file.c_str());
	for (const volume_t &v : volumes)
		fprintf(f, "disk %d%d%d%d %s\n", v.on, v.boot, v.floppy, v.locked,
			v.path.c_str());
	Gamepad_SaveSettings(f);
	bool ok = !ferror(f);
	ok = (fclose(f) == 0) && ok;
	return ok && rename(temp.c_str(), path.c_str()) == 0;
}

static void save_or_report(void)
{
	if (!save_settings())
		imgui_message_box("Error", "The settings could not be saved.", "OK");
}

static std::string pram_path(void)
{
	return settings_dir() + "/pram";
}

/* without a saved file the emulator's own defaults stay */
void Settings_LoadPRAM(unsigned char *pram, int size)
{
	std::vector<unsigned char> saved((size_t)size);
	FILE *f = fopen(pram_path().c_str(), "rb");
	if (!f)
		return;
	if (fread(saved.data(), 1, saved.size(), f) == saved.size())
		memcpy(pram, saved.data(), saved.size());
	fclose(f);
}

void Settings_SavePRAM(const unsigned char *pram, int size)
{
	std::string dir = settings_dir();
	mkdir(dir.substr(0, dir.rfind('/')).c_str(), 0777);
	mkdir(dir.c_str(), 0777);

	std::string temp = pram_path() + ".new";
	FILE *f = fopen(temp.c_str(), "wb");
	bool ok = f && fwrite(pram, 1, (size_t)size, f) == (size_t)size;
	if (f)
		ok = (fclose(f) == 0) && ok;
	if (!ok || rename(temp.c_str(), pram_path().c_str()) != 0)
		fprintf(stderr, "The PRAM could not be saved.\n");
}

static void clear_pram(void)
{
	if (remove(pram_path().c_str()) != 0 && errno != ENOENT)
		imgui_message_box("Error", strerror(errno), "OK");
	else
		imgui_message_box("Clear PRAM", "The PRAM has been cleared.", "OK");
}

/*
 *  Disks
 */

static void add_volume(const std::string &path)
{
	for (const volume_t &v : volumes)
		if (v.path == path)
			return;
	volumes.push_back({ path, true, volumes.empty(), false });
	selected_volume = (int)volumes.size() - 1;
}

/* Never overwrites: an existing file could be a disk with data on it */
static bool create_volume(const std::string &path, int megabytes)
{
	FILE *f = fopen(path.c_str(), "wbx");
	if (!f)
		return false;
	bool ok = ftruncate(fileno(f), (off_t)megabytes << 20) == 0;
	ok = (fclose(f) == 0) && ok;
	if (!ok)
		remove(path.c_str());
	return ok;
}

static void ask_create_volume(const std::string &path)
{
	static int megabytes;
	megabytes = 20;
	imgui_modal_open("Create disk", [path]() {
		ImGui::Text("%s", path.c_str());
		ImGui::InputInt("Size in MB", &megabytes, 1, 10);
		megabytes = std::max(1, std::min(2047, megabytes));
		bool done = false;
		if (ImGui::Button("Create", ImVec2(100, 0))) {
			if (create_volume(path, megabytes))
				add_volume(path);
			else
				imgui_message_box("Error", strerror(errno), "OK");
			done = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel", ImVec2(100, 0)))
			done = true;
		return done;
	});
}

static std::string size_text(const std::string &path)
{
	struct stat st;
	if (stat(path.c_str(), &st) != 0)
		return "missing";
	return imgui_format_size((uint64_t)st.st_size);
}

/* Linux won't let us write it, so the Mac sees it locked whatever we choose */
static bool host_read_only(const std::string &path)
{
	return access(path.c_str(), W_OK) != 0
		&& (errno == EACCES || errno == EROFS);
}

static void draw_volumes_pane(void)
{
	int move_from = -1, move_to = -1;
	float scale = ImGui::GetFontSize() / 15.0f;

	if (ImGui::BeginTable("volumes", 6, ImGuiTableFlags_Borders
		| ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
		ImVec2(0, 220 * scale)))
	{
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed, 30 * scale);
		ImGui::TableSetupColumn("Location");
		ImGui::TableSetupColumn("Boot", ImGuiTableColumnFlags_WidthFixed, 40 * scale);
		ImGui::TableSetupColumn("Floppy", ImGuiTableColumnFlags_WidthFixed, 50 * scale);
		ImGui::TableSetupColumn("Locked", ImGuiTableColumnFlags_WidthFixed, 50 * scale);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 90 * scale);
		ImGui::TableHeadersRow();
		for (int i = 0; i < (int)volumes.size(); i++) {
			volume_t &v = volumes[i];
			ImGui::PushID(i);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(1);
			if (ImGui::Selectable(v.path.c_str(), selected_volume == i,
				ImGuiSelectableFlags_SpanAllColumns
					| ImGuiSelectableFlags_AllowOverlap,
				ImVec2(0, ImGui::GetFrameHeight())))
			{
				selected_volume = i;
			}
			if (ImGui::BeginDragDropSource()) {
				ImGui::SetDragDropPayload("VOLUME_ROW", &i, sizeof i);
				ImGui::TextUnformatted(v.path.c_str());
				ImGui::EndDragDropSource();
			}
			if (ImGui::BeginDragDropTarget()) {
				if (const ImGuiPayload *payload =
					ImGui::AcceptDragDropPayload("VOLUME_ROW"))
				{
					move_from = *(const int *)payload->Data;
					move_to = i;
				}
				ImGui::EndDragDropTarget();
			}
			ImGui::TableSetColumnIndex(0);
			ImGui::Checkbox("##on", &v.on);
			ImGui::TableSetColumnIndex(2);
			if (ImGui::Checkbox("##boot", &v.boot) && v.boot)
				for (volume_t &other : volumes)
					other.boot = &other == &v;
			ImGui::TableSetColumnIndex(3);
			ImGui::Checkbox("##floppy", &v.floppy);
			if (!v.floppy) {
				v.locked = false;
			} else {
				ImGui::TableSetColumnIndex(4);
				bool read_only = host_read_only(v.path);
				bool shown = v.locked || read_only;
				ImGui::BeginDisabled(read_only);
				if (ImGui::Checkbox("##locked", &shown))
					v.locked = shown;
				ImGui::EndDisabled();
			}
			ImGui::TableSetColumnIndex(5);
			ImGui::TextUnformatted(size_text(v.path).c_str());
			ImGui::PopID();
		}
		ImGui::EndTable();
	}

	if (move_from >= 0 && move_from != move_to) {
		volume_t v = volumes[move_from];
		volumes.erase(volumes.begin() + move_from);
		volumes.insert(volumes.begin() + move_to, v);
		selected_volume = move_to;
	}

	if (ImGui::Button("Add...", ImVec2(120 * scale, 0))) {
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, "Add disk", NULL, "Add",
			add_volume, false, true);
	}
	ImGui::SameLine();
	if (ImGui::Button("Create...", ImVec2(120 * scale, 0))) {
		imgui_browse_open(IMGUI_BROWSE_SAVE_FILE, "Create disk", NULL,
			"Create", ask_create_volume);
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(selected_volume < 0
		|| selected_volume >= (int)volumes.size());
	if (ImGui::Button("Remove", ImVec2(120 * scale, 0))) {
		volumes.erase(volumes.begin() + selected_volume);
		selected_volume = -1;
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (ImGui::Button("Add Folder...", ImVec2(120 * scale, 0))) {
		imgui_browse_open(IMGUI_BROWSE_SELECT_FOLDER, "Shared folder",
			shared_folder.empty() ? NULL : shared_folder.c_str(),
			"Select",
			[](const std::string &path) { shared_folder = path; });
	}
	if (!shared_folder.empty()) {
		ImGui::Text("Shared folder: %s", shared_folder.c_str());
		ImGui::SameLine();
		if (ImGui::SmallButton("Remove##folder"))
			shared_folder.clear();
	}

	int enabled = (int)std::count_if(volumes.begin(), volumes.end(),
		[](const volume_t &v) { return v.on; });
	if (enabled > MAX_DRIVES)
		ImGui::Text("Only the first %d disks that are on will be used.", MAX_DRIVES);
}

/*
 *  Audio/Video and System
 */

static void draw_video_pane(void)
{
	ImGui::TextUnformatted("Start as:");
	ImGui::SameLine();
	if (ImGui::RadioButton("Window", !full_screen))
		full_screen = false;
	ImGui::SameLine();
	if (ImGui::RadioButton("Full screen", full_screen))
		full_screen = true;

	float width = 260 * ImGui::GetFontSize() / 15.0f;
	ImGui::SetNextItemWidth(width);
	ImGui::Combo("Resolution", &resolution, resolution_names,
		IM_ARRAYSIZE(resolution_names));
	ImGui::SetNextItemWidth(width / 3);
	if (ImGui::InputFloat("Scale factor", &scale_factor, 0.0f, 0.0f, "%g"))
		scale_factor = std::max(1.0f, std::min(4.0f, scale_factor));
	ImGui::Checkbox("Integer Scaling", &integer_scaling);
	ImGui::SameLine();
	ImGui::Checkbox("Nearest", &nearest);

	static const char *const renderer_labels[] = {
		"OpenGL (default)", "Software", "Vulkan" };
	ImGui::SetNextItemWidth(width);
	ImGui::Combo("Renderer", &renderer_choice, renderer_labels,
		IM_ARRAYSIZE(renderer_labels));
	ImGui::SameLine();
	ImGui::Checkbox("VSync", &vsync);
	ImGui::SeparatorText("Audio");
	ImGui::Checkbox("Enable sound output", &sound);
}

static void draw_input_pane(void)
{
	float scale = ImGui::GetFontSize() / 15.0f;

	ImGui::SeparatorText("Keyboard");
	ImGui::Checkbox("Use keycode file:", &use_keycodes);
	ImGui::BeginDisabled(!use_keycodes);
	static char buf[4096];
	snprintf(buf, sizeof buf, "%s", keycode_file.c_str());
	ImGui::SetNextItemWidth(380 * scale);
	if (ImGui::InputText("##keycodefile", buf, sizeof buf))
		keycode_file = buf;
	ImGui::SameLine();
	if (ImGui::Button("Browse...##keycodefile")) {
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, "Keycode file",
			keycode_file.c_str(), "Select",
			[](const std::string &p) { keycode_file = p; });
	}
	if (use_keycodes && !keycode_file.empty()
		&& access(keycode_file.c_str(), R_OK) != 0)
	{
		ImGui::TextUnformatted("This file cannot be read.");
	}
	ImGui::EndDisabled();

	ImGui::Checkbox("Swap Mac OS modifier keys", &swap_opt_cmd);
	ImGui::Text("%s  ->  Option", swap_opt_cmd ? "Super" : "Alt");
	ImGui::Text("%s  ->  Command", swap_opt_cmd ? "Alt" : "Super");

	ImGui::SeparatorText("Mouse");
	ImGui::Checkbox("Never grab the mouse", &never_grab);
	ImGui::TextUnformatted("Mouse wheel:");
	ImGui::SameLine();
	if (ImGui::RadioButton("Scrolls page", wheel_mode == 0))
		wheel_mode = 0;
	ImGui::SameLine();
	if (ImGui::RadioButton("Moves cursor:", wheel_mode != 0))
		wheel_mode = 1;
	ImGui::SameLine();
	ImGui::BeginDisabled(wheel_mode == 0);
	ImGui::SetNextItemWidth(90 * scale);
	if (ImGui::InputInt("lines", &wheel_lines))
		wheel_lines = std::max(-99, std::min(99, wheel_lines));
	ImGui::EndDisabled();

	Gamepad_DrawSettings();
}

static void draw_shortcuts(void)
{
	imgui_modal_open("Keyboard Shortcuts", []() {
		ImGui::SeparatorText("Settings");
		ImGui::TextUnformatted("Ctrl+S        Start");
		ImGui::TextUnformatted("Ctrl+Q        Quit");
		ImGui::SeparatorText("Emulator");
		ImGui::TextUnformatted("Ctrl+Return   Toggle full screen");
		ImGui::TextUnformatted("Ctrl+F9       Screenshot (~/naga68k-screenshots)");
		ImGui::TextUnformatted("Ctrl+F10      Next slower speed");
		ImGui::TextUnformatted("Ctrl+F11      Next faster speed");
		ImGui::TextUnformatted("Ctrl+F12      Speed limit off/on");
		ImGui::TextUnformatted("Left click    Grab mouse");
		ImGui::TextUnformatted("Middle click  Release mouse");
		ImGui::TextUnformatted("Right click   Control-click");
		ImGui::Spacing();
		return ImGui::Button("Close", ImVec2(120, 0));
	});
}

/* the printers lpstat lists; none if CUPS is not installed */
static std::vector<std::string> cups_printer_list(void)
{
	std::vector<std::string> names;
	FILE *f = popen("lpstat -e 2>/dev/null", "re");
	if (!f)
		return names;
	char line[256];
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (line[0])
			names.push_back(line);
	}
	pclose(f);
	return names;
}

static void draw_cups_printer(void)
{
	float scale = ImGui::GetFontSize() / 15.0f;

	ImGui::BeginDisabled(port_choice[0] != 2 && port_choice[1] != 2);
	ImGui::SetNextItemWidth(380 * scale);
	if (ImGui::BeginCombo("CUPS printer", cups_printer.empty()
		? "Default printer" : cups_printer.c_str()))
	{
		static std::vector<std::string> names;
		if (ImGui::IsWindowAppearing())
			names = cups_printer_list();
		if (ImGui::Selectable("Default printer", cups_printer.empty()))
			cups_printer.clear();
		for (const std::string &name : names)
			if (ImGui::Selectable(name.c_str(), name == cups_printer))
				cups_printer = name;
		ImGui::EndCombo();
	}
	ImGui::EndDisabled();
}

static void draw_ports_pane(void)
{
	float scale = ImGui::GetFontSize() / 15.0f;

	ImGui::SetNextItemWidth(200 * scale);
	ImGui::Combo("Modem port", &port_choice[0], port_names,
		IM_ARRAYSIZE(port_names));
	ImGui::SetNextItemWidth(200 * scale);
	ImGui::Combo("Printer port", &port_choice[1], port_names,
		IM_ARRAYSIZE(port_names));

	static char buf[4096];
	snprintf(buf, sizeof buf, "%s", filewriter_dir.c_str());
	ImGui::SetNextItemWidth(380 * scale);
	if (ImGui::InputTextWithHint("##filewriterdir",
		"MacOS Printouts in your home folder", buf, sizeof buf))
	{
		filewriter_dir = buf;
	}
	ImGui::SameLine();
	if (ImGui::Button("Browse...##filewriterdir")) {
		imgui_browse_open(IMGUI_BROWSE_SELECT_FOLDER, "FileWriter folder",
			filewriter_dir.c_str(), "Select",
			[](const std::string &p) { filewriter_dir = p; });
	}
	ImGui::SameLine();
	ImGui::TextUnformatted("FileWriter folder");

	draw_cups_printer();
}

static void draw_system_pane(void)
{
	float scale = ImGui::GetFontSize() / 15.0f;

	ImGui::TextUnformatted("Model: Macintosh II");
	ImGui::TextUnformatted("CPU: 68020 with FPU");
	ImGui::SetNextItemWidth(260 * scale);
	ImGui::Combo("RAM size", &ram_choice, ram_names, IM_ARRAYSIZE(ram_names));
	ImGui::Spacing();

	ImGui::SetNextItemWidth(260 * scale);
	ImGui::Combo("Speed limit", &speed, speed_names, NUM_SPEEDS);
	ImGui::TextDisabled(
		"Ctrl+F10 Slower Preset, Ctrl+F11 Faster Preset, "
		"Ctrl+F12 Governor Toggle");
	ImGui::Checkbox("Slow down while the Mac is idle", &auto_slow);

	static char buf[4096];
	snprintf(buf, sizeof buf, "%s", rom.c_str());
	ImGui::SetNextItemWidth(380 * scale);
	if (ImGui::InputTextWithHint("##rom", "MacII.ROM beside the emulator", buf, sizeof buf))
		rom = buf;
	ImGui::SameLine();
	if (ImGui::Button("Browse...")) {
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, "ROM file", rom.c_str(), "Select",
			[](const std::string &p) { rom = p; });
	}
	ImGui::SameLine();
	ImGui::TextUnformatted("ROM file");

	ImGui::Spacing();
	ImGui::Checkbox("Show settings window on startup", &show_at_start);
	if (!show_at_start)
		ImGui::TextDisabled("Start with --gui to see this window again.");
}

static bool draw_frame(void *)
{
	for (const std::string &path : imgui_app_take_drops())
		add_volume(path);

	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);
	ImGui::Begin("settings", NULL, ImGuiWindowFlags_NoDecoration
		| ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_NoBringToFrontOnFocus);

	if (ImGui::BeginMenuBar()) {
		if (ImGui::BeginMenu("File")) {
			if (ImGui::MenuItem("Start Naga68k", "Ctrl+S"))
				start_requested = true;
			if (ImGui::MenuItem("Save Settings"))
				save_or_report();
			if (ImGui::MenuItem("Clear PRAM"))
				clear_pram();
			ImGui::Separator();
			if (ImGui::MenuItem("Quit", "Ctrl+Q"))
				quit_requested = true;
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Help")) {
			if (ImGui::MenuItem("Keyboard Shortcuts"))
				draw_shortcuts();
			if (ImGui::MenuItem("About Naga68k"))
				imgui_message_box("About Naga68k",
					"24-Bit Macintosh II emulator for Linux. "
					"Designed by nerdistmonk and programmed by Claude. "
					"Licensed under GPL2. (Version 1.0)", "Close");
			ImGui::EndMenu();
		}
		ImGui::EndMenuBar();
	}

	if (imgui_modal_count() == 0 && ImGui::GetIO().KeyCtrl) {
		if (ImGui::IsKeyPressed(ImGuiKey_S, false))
			start_requested = true;
		if (ImGui::IsKeyPressed(ImGuiKey_Q, false))
			quit_requested = true;
	}

	if (ImGui::BeginTabBar("tabs")) {
		if (ImGui::BeginTabItem("Volumes")) {
			draw_volumes_pane();
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Audio/Video")) {
			draw_video_pane();
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Input")) {
			draw_input_pane();
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Ports")) {
			draw_ports_pane();
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("System")) {
			draw_system_pane();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}

	ImGui::Separator();
	float width = 120 * ImGui::GetFontSize() / 15.0f;
	if (ImGui::Button("Start", ImVec2(width, 0)))
		start_requested = true;
	ImGui::SameLine();
	if (ImGui::Button("Quit", ImVec2(width, 0)))
		quit_requested = true;

	ImGui::End();
	imgui_modals_draw();

	return !start_requested && !quit_requested;
}

/*
 *  Interface to the emulator
 */

int Settings_Run(int *argc, char **argv)
{
	int force_gui = -1;
	int force_speed = -1;
	int kept = 1;

	for (int i = 1; i < *argc; i++) {
		if (!strcmp(argv[i], "--gui")) {
			force_gui = 1;
		} else if (!strcmp(argv[i], "--no-gui")) {
			force_gui = 0;
		} else if (!strcmp(argv[i], "--speed") && i + 1 < *argc) {
			int n = atoi(argv[++i]);
			if (n >= 1 && n <= NUM_SPEEDS)
				force_speed = n - 1;
			else
				fprintf(stderr, "--speed takes 1 to %d\n", NUM_SPEEDS);
		} else {
			argv[kept++] = argv[i];
		}
	}
	argv[kept] = NULL;
	*argc = kept;

	load_settings();
	Gamepad_SetConfigDir(settings_dir().c_str());

	if (force_gui == 1 || (force_gui < 0 && show_at_start)) {
		float scale = 1.0f;
		if (SDL_InitSubSystem(SDL_INIT_VIDEO)) {
			float s = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
			if (s > 0.0f)
				scale = s;
		}
		/* for the controller list in Remap Controller */
		if (SDL_InitSubSystem(SDL_INIT_GAMEPAD))
			Gamepad_LoadDatabase();
		if (imgui_app_run("Naga68k Settings", (int)(860 * scale),
			(int)(640 * scale), draw_frame, NULL))
		{
			if (!start_requested)
				return 0;
			if (!save_settings())
				fprintf(stderr, "The settings could not be saved.\n");
		}
	}

	if (force_speed >= 0)
		speed = force_speed;

	if (!load_keycodes())
		fprintf(stderr, "Cannot read the keycode file %s\n", keycode_file.c_str());

	/* the boot disk goes in first */
	boot_order.clear();
	boot_floppy.clear();
	boot_locked.clear();
	for (int boot = 1; boot >= 0; boot--)
		for (const volume_t &v : volumes)
			if (v.on && v.boot == (boot != 0)) {
				boot_order.push_back(v.path);
				boot_floppy.push_back(v.floppy);
				boot_locked.push_back(v.floppy && v.locked);
			}

	return 1;
}

const char *Settings_ROM(void)
{
	return rom.empty() ? NULL : rom.c_str();
}

int Settings_DiskCount(void)
{
	return std::min((int)boot_order.size(), MAX_DRIVES);
}

const char *Settings_Disk(int i)
{
	return boot_order[i].c_str();
}

int Settings_DiskIsFloppy(int i)
{
	return boot_floppy[i];
}

int Settings_DiskIsLocked(int i)
{
	return boot_locked[i];
}

const char *Settings_SharedFolder(void)
{
	return shared_folder.empty() ? NULL : shared_folder.c_str();
}

int Settings_Speed(void)
{
	return speed;
}

const char *Settings_SpeedName(int i)
{
	return speed_names[i];
}

int Settings_AutoSlow(void)
{
	return auto_slow;
}

void Settings_Input(input_options *options)
{
	options->swap_opt_cmd = swap_opt_cmd;
	options->never_grab = never_grab;
	options->wheel_mode = wheel_mode;
	options->wheel_lines = wheel_lines;
	options->keycodes = keycodes;
}

int Settings_PortIsFileWriter(int port)
{
	return port_choice[port] == 1;
}

int Settings_PortIsCups(int port)
{
	return port_choice[port] == 2;
}

const char *Settings_CupsPrinter(void)
{
	return cups_printer.c_str();
}

const char *Settings_FileWriterDir(void)
{
	static std::string dir;
	const char *fallback = filewriter_default_dir();

	dir = !filewriter_dir.empty() ? filewriter_dir
		: fallback ? fallback : ".";
	return dir.c_str();
}

int Settings_RAM(void)
{
	return ram_sizes[ram_choice];
}

void Settings_Resolution(int *width, int *height)
{
	*width = resolutions[resolution][0];
	*height = resolutions[resolution][1];
}

void Settings_Video(video_options *options)
{
	options->scale = scale_factor;
	options->fullscreen = full_screen;
	options->integer_scaling = integer_scaling;
	options->nearest = nearest;
	options->vsync = vsync;
	options->renderer = renderer_names[renderer_choice];
}

int Settings_FullScreen(void)
{
	return full_screen;
}

int Settings_Sound(void)
{
	return sound;
}
