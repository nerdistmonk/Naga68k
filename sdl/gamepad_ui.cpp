/*
 *  gamepad_ui.cpp - the Gamepad part of the Input tab, and remapping
 */

#include <algorithm>
#include "imgui.h"
#include "imgui_app.h"
#include "gamepad_config.h"

static const char *const pointer_names[GAMEPAD_POINTER_COUNT] = {
	"None", "Left stick", "Right stick", "D-pad"
};
static const char *const mode_names[] = {
	"Like a mouse (moves while held)", "Like a joystick (position on screen)"
};

/* the Mac keys offered for bindings, as ADB keycodes */
static const struct {
	int code;
	const char *name;
} mac_keys[] = {
	{ 0, "A" }, { 11, "B" }, { 8, "C" }, { 2, "D" }, { 14, "E" }, { 3, "F" },
	{ 5, "G" }, { 4, "H" }, { 34, "I" }, { 38, "J" }, { 40, "K" }, { 37, "L" },
	{ 46, "M" }, { 45, "N" }, { 31, "O" }, { 35, "P" }, { 12, "Q" }, { 15, "R" },
	{ 1, "S" }, { 17, "T" }, { 32, "U" }, { 9, "V" }, { 13, "W" }, { 7, "X" },
	{ 16, "Y" }, { 6, "Z" },
	{ 29, "0" }, { 18, "1" }, { 19, "2" }, { 20, "3" }, { 21, "4" }, { 23, "5" },
	{ 22, "6" }, { 26, "7" }, { 28, "8" }, { 25, "9" },
	{ 50, "`" }, { 27, "-" }, { 24, "=" }, { 33, "[" }, { 30, "]" }, { 42, "\\" },
	{ 41, ";" }, { 39, "'" }, { 43, "," }, { 47, "." }, { 44, "/" },
	{ 36, "Return" }, { 48, "Tab" }, { 49, "Space" }, { 51, "Delete" },
	{ 53, "Escape" }, { 117, "Forward Delete" }, { 114, "Help" }, { 115, "Home" },
	{ 116, "Page Up" }, { 119, "End" }, { 121, "Page Down" },
	{ 56, "Shift" }, { 57, "Caps Lock" }, { 54, "Control" }, { 58, "Option" },
	{ 55, "Command" },
	{ 59, "Left Arrow" }, { 60, "Right Arrow" }, { 61, "Down Arrow" },
	{ 62, "Up Arrow" },
	{ 122, "F1" }, { 120, "F2" }, { 99, "F3" }, { 118, "F4" }, { 96, "F5" },
	{ 97, "F6" }, { 98, "F7" }, { 100, "F8" }, { 101, "F9" }, { 109, "F10" },
	{ 103, "F11" }, { 111, "F12" },
	{ 82, "Keypad 0" }, { 83, "Keypad 1" }, { 84, "Keypad 2" },
	{ 85, "Keypad 3" }, { 86, "Keypad 4" }, { 87, "Keypad 5" },
	{ 88, "Keypad 6" }, { 89, "Keypad 7" }, { 91, "Keypad 8" },
	{ 92, "Keypad 9" }, { 65, "Keypad ." }, { 69, "Keypad +" },
	{ 78, "Keypad -" }, { 67, "Keypad *" }, { 75, "Keypad /" },
	{ 76, "Keypad Enter" },
};

static const char *binding_name(int code)
{
	if (code == GAMEPAD_MOUSE_BUTTON)
		return "Mouse button";
	if (code == GAMEPAD_CONTROL_CLICK)
		return "Control-click";
	for (const auto &key : mac_keys)
		if (key.code == code)
			return key.name;
	return "None";
}

static bool binding_item(const char *name, int value, int *code)
{
	if (!ImGui::Selectable(name, value == *code))
		return false;
	*code = value;
	return true;
}

/* returns true when the user picks a binding */
static bool binding_combo(const char *id, int *code)
{
	bool changed = false;
	if (ImGui::BeginCombo(id, binding_name(*code))) {
		changed |= binding_item("None", GAMEPAD_NO_KEY, code);
		changed |= binding_item("Mouse button", GAMEPAD_MOUSE_BUTTON, code);
		changed |= binding_item("Control-click", GAMEPAD_CONTROL_CLICK, code);
		ImGui::Separator();
		for (const auto &key : mac_keys)
			changed |= binding_item(key.name, key.code, code);
		ImGui::EndCombo();
	}
	return changed;
}

static const char *controller_name(SDL_JoystickID id)
{
	const char *name = SDL_GetGamepadNameForID(id);
	return name ? name : "Unknown controller";
}

static bool draw_remap_controller(void)
{
	static SDL_JoystickID selected_id;
	float scale = ImGui::GetFontSize() / 15.0f;
	int count = 0;
	SDL_JoystickID *ids = SDL_GetGamepads(&count);

	if (!ids || count == 0) {
		ImGui::TextUnformatted("No controllers detected.");
	} else {
		int selected = 0;
		for (int i = 0; i < count; i++)
			if (ids[i] == selected_id)
				selected = i;
		selected_id = ids[selected];

		ImGui::SetNextItemWidth(360 * scale);
		if (ImGui::BeginCombo("Controller", controller_name(selected_id))) {
			for (int i = 0; i < count; i++) {
				ImGui::PushID(i);
				if (ImGui::Selectable(controller_name(ids[i]), i == selected))
					selected_id = ids[i];
				ImGui::PopID();
			}
			ImGui::EndCombo();
		}

		char guid[64];
		SDL_GUIDToString(SDL_GetGamepadGUIDForID(selected_id), guid,
			sizeof guid);
		int codes[GAMEPAD_CONTROL_COUNT];
		gamepad_get_bindings(guid, codes);

		bool changed = false;
		if (ImGui::BeginChild("bindings", ImVec2(500 * scale, 360 * scale),
				ImGuiChildFlags_Borders)
			&& ImGui::BeginTable("controls", 2))
		{
			ImGui::TableSetupColumn("Control",
				ImGuiTableColumnFlags_WidthFixed, 220 * scale);
			ImGui::TableSetupColumn("Mac key",
				ImGuiTableColumnFlags_WidthStretch);
			for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++) {
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted(gamepad_controls[c].label);
				ImGui::TableSetColumnIndex(1);
				if (gamepad_moves_pointer(c, gamepad_settings.pointer)) {
					ImGui::AlignTextToFramePadding();
					ImGui::TextDisabled("Moves the pointer");
					continue;
				}
				ImGui::PushID(c);
				ImGui::SetNextItemWidth(200 * scale);
				changed |= binding_combo("##key", &codes[c]);
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		ImGui::EndChild();
		if (changed)
			gamepad_set_bindings(guid, codes);
	}
	SDL_free(ids);

	ImGui::Spacing();
	return ImGui::Button("Close", ImVec2(120 * scale, 0));
}

void Gamepad_DrawSettings(void)
{
	float scale = ImGui::GetFontSize() / 15.0f;

	ImGui::SeparatorText("Gamepad");

	char buf[4096];
	snprintf(buf, sizeof buf, "%s", gamepad_settings.database.c_str());
	ImGui::TextUnformatted("Controller database:");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(300 * scale);
	if (ImGui::InputTextWithHint("##gamecontrollerdb", "automatic", buf,
			sizeof buf))
		gamepad_settings.database = buf;
	if (ImGui::IsItemDeactivatedAfterEdit())
		Gamepad_LoadDatabase();
	ImGui::SameLine();
	if (ImGui::Button("Browse...##gamecontrollerdb")) {
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, "Controller database",
			gamepad_settings.database.c_str(), "Select",
			[](const std::string &p) {
				gamepad_settings.database = p;
				Gamepad_LoadDatabase();
			});
	}

	ImGui::SetNextItemWidth(200 * scale);
	ImGui::Combo("Moves the pointer", &gamepad_settings.pointer, pointer_names,
		GAMEPAD_POINTER_COUNT);
	ImGui::BeginDisabled(gamepad_settings.pointer == GAMEPAD_POINTER_NONE);
	int mode = gamepad_settings.joystick;
	ImGui::SetNextItemWidth(300 * scale);
	if (ImGui::Combo("Pointer mode", &mode, mode_names, IM_ARRAYSIZE(mode_names)))
		gamepad_settings.joystick = mode != 0;
	ImGui::BeginDisabled(gamepad_settings.joystick);
	ImGui::SetNextItemWidth(120 * scale);
	if (ImGui::InputInt("Pointer speed (pixels per second)",
			&gamepad_settings.speed, 50, 500))
		gamepad_settings.speed =
			std::max(50, std::min(5000, gamepad_settings.speed));
	ImGui::EndDisabled();
	ImGui::EndDisabled();

	if (ImGui::Button("Remap Controller..."))
		imgui_modal_open("Remap Controller", draw_remap_controller);
}
