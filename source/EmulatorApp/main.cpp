#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "EmulatorCore/NESEmulator.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr std::array<const char*, 8> buttonNames = {
	"A", "B", "Select", "Start", "Up", "Down", "Left", "Right"
};
constexpr std::array<const char*, 8> settingNames = {
	"key_a", "key_b", "key_select", "key_start",
	"key_up", "key_down", "key_left", "key_right"
};
constexpr std::array<const char*, 5> soundChannelNames = {
	"sound_pulse1", "sound_pulse2", "sound_triangle", "sound_noise", "sound_dmc"
};

struct AppSettings {
	std::string romDirectory = "roms";
	std::string lastROM;
	std::array<SDL_Keycode, 8> keys = {
		SDLK_C, SDLK_V, SDLK_Z, SDLK_X,
		SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT
	};
	bool vsync = true;
	float soundVolume = 1.0f;
	bool soundMuted = false;
	std::array<bool, 5> soundChannels = {true, true, true, true, true};
};

enum class DialogKind {
	None,
	OpenROM,
	ChooseDirectory
};

struct DialogState {
	std::mutex mutex;
	DialogKind kind = DialogKind::None;
	bool pending = false;
	bool completed = false;
	bool failed = false;
	std::string selectedPath;
};

std::string JoinPath(const std::string& directory, const std::string& filename) {
	if (directory.empty()) return filename;
	const char last = directory.back();
	if (last == '/' || last == '\\') return directory + filename;
	return directory + "/" + filename;
}

std::string BaseName(const std::string& path) {
	const size_t separator = path.find_last_of("/\\");
	return separator == std::string::npos ? path : path.substr(separator + 1);
}

std::string FindDefaultROMDirectory() {
	char* currentDirectoryValue = SDL_GetCurrentDirectory();
	if (currentDirectoryValue == nullptr) return "roms";
	std::string directory(currentDirectoryValue);
	SDL_free(currentDirectoryValue);

	while (!directory.empty()) {
		const std::string candidate = JoinPath(directory, "roms");
		SDL_PathInfo info{};
		if (SDL_GetPathInfo(candidate.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
			return candidate;
		}

		const size_t separator = directory.find_last_of("/\\");
		if (separator == std::string::npos || separator == 0) {
			break;
		}
		if (separator == 2 && directory[1] == ':') {
			if (directory.size() == 3) break;
			directory.resize(3);
		}
		else {
			directory.resize(separator);
		}
	}
	return "roms";
}

bool SaveSettings(const AppSettings& settings, const std::string& settingsPath, std::string& error) {
	std::ostringstream contents;
	contents << "rom_directory=" << settings.romDirectory << '\n';
	contents << "last_rom=" << settings.lastROM << '\n';
	contents << "vsync=" << (settings.vsync ? 1 : 0) << '\n';
	contents << "sound_volume=" << settings.soundVolume << '\n';
	contents << "sound_mute=" << (settings.soundMuted ? 1 : 0) << '\n';
	for (size_t i = 0; i < soundChannelNames.size(); i++) {
		contents << soundChannelNames[i] << '=' << (settings.soundChannels[i] ? 1 : 0) << '\n';
	}
	for (size_t i = 0; i < settingNames.size(); i++) {
		contents << settingNames[i] << '=' << settings.keys[i] << '\n';
	}

	const std::string data = contents.str();
	if (!SDL_SaveFile(settingsPath.c_str(), data.data(), data.size())) {
		error = std::string("Could not save settings: ") + SDL_GetError();
		return false;
	}
	return true;
}

bool LoadSettings(AppSettings& settings, const std::string& settingsPath, std::string& error) {
	SDL_PathInfo pathInfo{};
	if (!SDL_GetPathInfo(settingsPath.c_str(), &pathInfo)) {
		return true;
	}
	if (pathInfo.type != SDL_PATHTYPE_FILE) {
		error = "The settings path exists but is not a file.";
		return false;
	}

	size_t size = 0;
	char* data = static_cast<char*>(SDL_LoadFile(settingsPath.c_str(), &size));
	if (data == nullptr) {
		error = std::string("Could not read settings: ") + SDL_GetError();
		return false;
	}

	std::istringstream contents(std::string(data, size));
	SDL_free(data);

	std::string line;
	while (std::getline(contents, line)) {
		const size_t separator = line.find('=');
		if (separator == std::string::npos) continue;

		const std::string name = line.substr(0, separator);
		const std::string value = line.substr(separator + 1);
		if (name == "rom_directory") {
			settings.romDirectory = value;
		}
		else if (name == "last_rom") {
			settings.lastROM = value;
		}
		else if (name == "vsync") {
			settings.vsync = value == "1";
		}
		else if (name == "sound_volume") {
			float volume = 0;
			const char* begin = value.data();
			const char* end = begin + value.size();
			const auto parsed = std::from_chars(begin, end, volume);
			if (parsed.ec == std::errc{} && parsed.ptr == end) {
				settings.soundVolume = std::clamp(volume, 0.0f, 1.0f);
			}
		}
		else if (name == "sound_mute") {
			settings.soundMuted = value == "1";
		}
		else {
			for (size_t i = 0; i < soundChannelNames.size(); i++) {
				if (name == soundChannelNames[i]) {
					settings.soundChannels[i] = value == "1";
					break;
				}
			}
			for (size_t i = 0; i < settingNames.size(); i++) {
				if (name != settingNames[i]) continue;
				int32_t key = 0;
				const char* begin = value.data();
				const char* end = begin + value.size();
				const auto parsed = std::from_chars(begin, end, key);
				if (parsed.ec == std::errc{} && parsed.ptr == end &&
					SDL_GetScancodeFromKey(static_cast<SDL_Keycode>(key), nullptr) != SDL_SCANCODE_UNKNOWN) {
					settings.keys[i] = static_cast<SDL_Keycode>(key);
				}
				break;
			}
		}
	}
	return true;
}

bool RefreshROMList(const std::string& directory, std::vector<std::string>& romPaths, std::string& error) {
	romPaths.clear();
	if (directory.empty()) {
		error = "Choose a ROM directory in Settings.";
		return false;
	}

	int count = 0;
	char** entries = SDL_GlobDirectory(directory.c_str(), "*.nes", SDL_GLOB_CASEINSENSITIVE, &count);
	if (entries == nullptr) {
		error = std::string("Could not read ROM directory: ") + SDL_GetError();
		return false;
	}

	for (int i = 0; i < count; i++) {
		const std::string fullPath = JoinPath(directory, entries[i]);
		SDL_PathInfo info{};
		if (SDL_GetPathInfo(fullPath.c_str(), &info) && info.type == SDL_PATHTYPE_FILE) {
			romPaths.push_back(fullPath);
		}
	}
	SDL_free(entries);
	std::sort(romPaths.begin(), romPaths.end());
	error.clear();
	return true;
}

void SDLCALL OnFileDialog(void* userdata, const char* const* filelist, int) {
	auto* state = static_cast<DialogState*>(userdata);
	std::lock_guard<std::mutex> lock(state->mutex);
	state->failed = filelist == nullptr;
	state->selectedPath.clear();
	if (filelist != nullptr && filelist[0] != nullptr) {
		state->selectedPath = filelist[0];
	}
	state->completed = true;
}

void LaunchOpenROMDialog(SDL_Window* window, const AppSettings& settings, DialogState& state) {
	{
		std::lock_guard<std::mutex> lock(state.mutex);
		if (state.pending) return;
		state.kind = DialogKind::OpenROM;
		state.pending = true;
		state.completed = false;
		state.failed = false;
		state.selectedPath.clear();
	}
	const SDL_DialogFileFilter filter = { "NES ROM", "nes" };
	const char* directory = settings.romDirectory.empty() ? nullptr : settings.romDirectory.c_str();
	SDL_ShowOpenFileDialog(OnFileDialog, &state, window, &filter, 1, directory, false);
}

void LaunchChooseDirectoryDialog(SDL_Window* window, const AppSettings& settings, DialogState& state) {
	{
		std::lock_guard<std::mutex> lock(state.mutex);
		if (state.pending) return;
		state.kind = DialogKind::ChooseDirectory;
		state.pending = true;
		state.completed = false;
		state.failed = false;
		state.selectedPath.clear();
	}
	const char* directory = settings.romDirectory.empty() ? nullptr : settings.romDirectory.c_str();
	SDL_ShowOpenFolderDialog(OnFileDialog, &state, window, directory, false);
}

void SDLCALL AudioCallback(void* userdata, SDL_AudioStream* stream,
	int additional_amount, int) {
	auto* apu = static_cast<APU*>(userdata);
	if (additional_amount <= 0) return;
	const int frameCount = additional_amount / static_cast<int>(sizeof(float));
	std::vector<float> samples(static_cast<size_t>(frameCount));
	apu->PopSamples(samples.data(), samples.size());
	SDL_PutAudioStreamData(stream, samples.data(), frameCount * static_cast<int>(sizeof(float)));
}

}

int main(int argc, char* argv[]) {
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_AUDIO)) {
		SDL_Log("SDL_Init failed: %s", SDL_GetError());
		return 1;
	}

	char* prefPathValue = SDL_GetPrefPath("Asuart", "NES Emulator");
	if (prefPathValue == nullptr) {
		SDL_Log("Could not get application settings directory: %s", SDL_GetError());
		SDL_Quit();
		return 1;
	}
	const std::string prefPath(prefPathValue);
	SDL_free(prefPathValue);

	AppSettings settings;
	settings.romDirectory = FindDefaultROMDirectory();
	const std::string settingsPath = JoinPath(prefPath, "settings.ini");
	std::string statusMessage;
	if (!LoadSettings(settings, settingsPath, statusMessage)) {
		SDL_Log("%s", statusMessage.c_str());
	}

	SDL_Window* window = SDL_CreateWindow(
		"NES Emulator", 1280, 800,
		SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
	);
	if (window == nullptr) {
		SDL_Log("Window creation failed: %s", SDL_GetError());
		SDL_Quit();
		return 1;
	}

	SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
	if (renderer == nullptr) {
		SDL_Log("Renderer creation failed: %s", SDL_GetError());
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}
	if (!SDL_SetRenderVSync(renderer, settings.vsync ? 1 : 0)) {
		statusMessage = std::string("Could not set vertical sync: ") + SDL_GetError();
	}

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& imguiIO = ImGui::GetIO();
	imguiIO.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	imguiIO.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	const std::string imguiSettingsPath = JoinPath(prefPath, "imgui.ini");
	imguiIO.IniFilename = imguiSettingsPath.c_str();
	ImGui::StyleColorsDark();

	if (!ImGui_ImplSDL3_InitForSDLRenderer(window, renderer)) {
		SDL_Log("ImGui SDL initialization failed.");
		ImGui::DestroyContext();
		SDL_DestroyRenderer(renderer);
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}
	if (!ImGui_ImplSDLRenderer3_Init(renderer)) {
		SDL_Log("ImGui renderer initialization failed.");
		ImGui_ImplSDL3_Shutdown();
		ImGui::DestroyContext();
		SDL_DestroyRenderer(renderer);
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}

	static_assert(sizeof(Color) == 3, "Color pixels must be packed RGB bytes.");
	SDL_Texture* screenTexture = SDL_CreateTexture(
		renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING,
		static_cast<int>(screenWidth), static_cast<int>(screenHeight)
	);
	if (screenTexture == nullptr) {
		SDL_Log("Texture creation failed: %s", SDL_GetError());
		ImGui_ImplSDLRenderer3_Shutdown();
		ImGui_ImplSDL3_Shutdown();
		ImGui::DestroyContext();
		SDL_DestroyRenderer(renderer);
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}
	if (!SDL_SetTextureScaleMode(screenTexture, SDL_SCALEMODE_NEAREST)) {
		statusMessage = std::string("Could not set screen scaling mode: ") + SDL_GetError();
		SDL_Log("%s", statusMessage.c_str());
	}

	NesEmulator emulator;
	emulator.apu.SetVolume(settings.soundVolume);
	emulator.apu.SetMuted(settings.soundMuted);
	for (size_t i = 0; i < settings.soundChannels.size(); i++) {
		emulator.apu.SetChannelEnabled(static_cast<uint8_t>(i), settings.soundChannels[i]);
	}
	SDL_AudioSpec audioSpec{SDL_AUDIO_F32, 1, 48000};
	SDL_AudioStream* audioStream = SDL_OpenAudioDeviceStream(
		SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &audioSpec, AudioCallback, &emulator.apu);
	if (audioStream == nullptr) {
		statusMessage = std::string("Could not open audio device: ") + SDL_GetError();
		SDL_Log("%s", statusMessage.c_str());
	}
	else if (!SDL_ResumeAudioStreamDevice(audioStream)) {
		statusMessage = std::string("Could not resume audio device: ") + SDL_GetError();
		SDL_Log("%s", statusMessage.c_str());
		SDL_DestroyAudioStream(audioStream);
		audioStream = nullptr;
	}
	std::vector<std::string> romPaths;
	std::string romListError;
	RefreshROMList(settings.romDirectory, romPaths, romListError);
	int selectedROM = romPaths.empty() ? -1 : 0;
	bool paused = false;
	bool settingsOpen = false;
	bool debuggerOpen = true;
	bool running = true;
	bool stepFrameRequested = false;
	uint8_t frameCycleIndex = 0;
	int captureButton = -1;
	uint64_t frameCount = 0;
	DialogState dialogState;

	auto saveSettings = [&]() {
		std::string error;
		if (!SaveSettings(settings, settingsPath, error)) {
			statusMessage = error;
			SDL_Log("%s", error.c_str());
			return false;
		}
		statusMessage = "Settings saved.";
		return true;
	};

	auto loadROM = [&](const std::string& path) {
		size_t romSize = 0;
		void* romData = SDL_LoadFile(path.c_str(), &romSize);
		if (romData == nullptr) {
			statusMessage = std::string("Could not read ROM: ") + SDL_GetError();
			SDL_Log("%s", statusMessage.c_str());
			return false;
		}
		if (romSize > std::numeric_limits<uint32_t>::max()) {
			SDL_free(romData);
			statusMessage = "ROM file is too large.";
			return false;
		}

		const bool loaded = emulator.LoadROM(static_cast<const uint8_t*>(romData), static_cast<uint32_t>(romSize));
		SDL_free(romData);
		if (!loaded) {
			statusMessage = "Invalid or unsupported NES ROM.";
			return false;
		}

		settings.lastROM = path;
		paused = false;
		frameCount = 0;
		const std::string loadedMessage = std::string("Loaded ") + BaseName(path);
		if (saveSettings()) {
			statusMessage = loadedMessage;
		}
		return true;
	};

	if (argc > 1) {
		loadROM(argv[1]);
	}
	else if (!settings.lastROM.empty()) {
		loadROM(settings.lastROM);
	}

	while (running) {
		bool openROMDialogRequested = false;
		bool chooseDirectoryRequested = false;
		SDL_Event event;
		while (SDL_PollEvent(&event)) {
			ImGui_ImplSDL3_ProcessEvent(&event);
			if (event.type == SDL_EVENT_QUIT) {
				running = false;
			}
			else if (event.type == SDL_EVENT_DROP_FILE && event.drop.data != nullptr) {
				const std::string droppedPath(event.drop.data);
				loadROM(droppedPath);
			}
			else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
				emulator.io.keyStates.fill(0);
			}
			else if (captureButton >= 0 && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
				if (event.key.key != SDLK_ESCAPE && event.key.key != SDLK_UNKNOWN) {
					settings.keys[static_cast<size_t>(captureButton)] = event.key.key;
					saveSettings();
				}
				captureButton = -1;
			}
			else if (event.type == SDL_EVENT_KEY_DOWN &&
				(event.key.mod & SDL_KMOD_CTRL) != 0 && event.key.key == SDLK_O) {
				openROMDialogRequested = true;
			}
		}

		DialogKind completedDialog = DialogKind::None;
		std::string dialogPath;
		bool dialogFailed = false;
		{
			std::lock_guard<std::mutex> lock(dialogState.mutex);
			if (dialogState.completed) {
				completedDialog = dialogState.kind;
				dialogPath = dialogState.selectedPath;
				dialogFailed = dialogState.failed;
				dialogState.pending = false;
				dialogState.completed = false;
				dialogState.kind = DialogKind::None;
			}
		}
		if (dialogFailed) {
			statusMessage = "The file dialog failed.";
		}
		else if (!dialogPath.empty() && completedDialog == DialogKind::OpenROM) {
			loadROM(dialogPath);
		}
		else if (!dialogPath.empty() && completedDialog == DialogKind::ChooseDirectory) {
			settings.romDirectory = dialogPath;
			RefreshROMList(settings.romDirectory, romPaths, romListError);
			selectedROM = romPaths.empty() ? -1 : 0;
			saveSettings();
		}

		ImGui_ImplSDLRenderer3_NewFrame();
		ImGui_ImplSDL3_NewFrame();
		ImGui::NewFrame();
		ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

		const bool keyboardCaptured = ImGui::GetIO().WantTextInput || settingsOpen || captureButton >= 0;
		if (emulator.m_romLoaded && !keyboardCaptured) {
			int numKeys = 0;
			const bool* keyboard = SDL_GetKeyboardState(&numKeys);
			for (size_t i = 0; i < settings.keys.size(); i++) {
				const SDL_Scancode scancode = SDL_GetScancodeFromKey(settings.keys[i], nullptr);
				emulator.io.keyStates[i] =
					scancode != SDL_SCANCODE_UNKNOWN &&
					static_cast<int>(scancode) < numKeys &&
					keyboard[scancode] ? 1 : 0;
			}
		}
		else {
			emulator.io.keyStates.fill(0);
		}

		if (emulator.m_romLoaded && !paused) {
			const int32_t frameCycles = frameCycleIndex == 2 ? 29780 : 29781;
			emulator.Run(frameCycles);
			frameCycleIndex = (frameCycleIndex + 1) % 3;
		}
		else if (emulator.m_romLoaded && stepFrameRequested) {
			emulator.ppu.frameReady = false;
			while (!emulator.ppu.frameReady) {
				emulator.Run(1);
			}
			stepFrameRequested = false;
		}
		if (emulator.ppu.frameReady) {
			frameCount++;
			emulator.ppu.frameReady = false;
		}

		if (ImGui::BeginMainMenuBar()) {
			if (ImGui::BeginMenu("File")) {
				if (ImGui::MenuItem("Open ROM...", "Ctrl+O")) {
					openROMDialogRequested = true;
				}
				if (ImGui::MenuItem("Refresh ROM list")) {
					RefreshROMList(settings.romDirectory, romPaths, romListError);
					selectedROM = romPaths.empty() ? -1 : 0;
				}
				ImGui::Separator();
				if (ImGui::MenuItem("Quit")) running = false;
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Emulation")) {
				if (ImGui::MenuItem(paused ? "Resume" : "Pause")) paused = !paused;
				if (ImGui::MenuItem("Reset", nullptr, false, emulator.m_romLoaded)) {
					emulator.Reset();
					frameCount = 0;
				}
				if (ImGui::MenuItem("Step one frame", nullptr, false, emulator.m_romLoaded && paused)) {
					stepFrameRequested = true;
				}
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("View")) {
				ImGui::MenuItem("Debugger", nullptr, &debuggerOpen);
				ImGui::MenuItem("Settings", nullptr, &settingsOpen);
				ImGui::EndMenu();
			}
			ImGui::EndMainMenuBar();
		}

		ImGui::Begin("ROM Library");
		ImGui::TextWrapped("Directory: %s", settings.romDirectory.c_str());
		if (ImGui::Button("Choose directory...")) chooseDirectoryRequested = true;
		ImGui::SameLine();
		if (ImGui::Button("Refresh")) {
			RefreshROMList(settings.romDirectory, romPaths, romListError);
			selectedROM = romPaths.empty() ? -1 : 0;
		}
		if (!romListError.empty()) {
			ImGui::TextWrapped("%s", romListError.c_str());
		}
		else if (romPaths.empty()) {
			ImGui::TextUnformatted("No .nes ROM files found in this directory.");
		}
		else {
			for (size_t i = 0; i < romPaths.size(); i++) {
				const bool selected = selectedROM == static_cast<int>(i);
				if (ImGui::Selectable(BaseName(romPaths[i]).c_str(), selected)) {
					selectedROM = static_cast<int>(i);
				}
			}
		}
		if (selectedROM >= 0 && selectedROM < static_cast<int>(romPaths.size())) {
			if (ImGui::Button("Load selected ROM")) {
				loadROM(romPaths[static_cast<size_t>(selectedROM)]);
			}
		}
		ImGui::End();

		ImGui::Begin("NES Screen");
		if (emulator.m_romLoaded) {
			const ImVec2 available = ImGui::GetContentRegionAvail();
			const float scale = std::max(0.0f, std::min(
				available.x / static_cast<float>(screenWidth),
				available.y / static_cast<float>(screenHeight)
			));
			ImGui::Image((ImTextureID)(intptr_t)screenTexture,
				ImVec2(screenWidth * scale, screenHeight * scale));
		}
		else {
			ImGui::TextUnformatted("Open a ROM from the library or File menu.");
		}
		ImGui::End();

		if (debuggerOpen) {
			ImGui::Begin("Debugger", &debuggerOpen);
			if (!emulator.m_romLoaded) {
				ImGui::TextUnformatted("Load a ROM to inspect emulator state.");
			}
			else {
				const EmulatorDebugState debug = emulator.GetDebugState();
				ImGui::Text("State: %s", paused ? "Paused" : "Running");
				ImGui::Text("Frame: %llu", static_cast<unsigned long long>(frameCount));
				ImGui::Text("ROM: %s", BaseName(settings.lastROM).c_str());
				ImGui::Text("Mapper %u  PRG %u  CHR %u",
					emulator.bus.romInfo.mapper,
					emulator.bus.romInfo.PRGROMcount,
					emulator.bus.romInfo.CHRROMcount);
				ImGui::Separator();
				ImGui::Text("CPU  PC=%04X  A=%02X  X=%02X  Y=%02X",
					static_cast<unsigned>(debug.programCounter),
					static_cast<unsigned>(debug.accumulator), static_cast<unsigned>(debug.x),
					static_cast<unsigned>(debug.y));
				ImGui::Text("     SP=%02X  P=%02X  cycles=%llu",
					static_cast<unsigned>(debug.stackPointer),
					static_cast<unsigned>(debug.status), static_cast<unsigned long long>(debug.cpuCycles));
				ImGui::Text("PPU  scanline=%u  dot=%u",
					static_cast<unsigned>(debug.ppuScanline), static_cast<unsigned>(debug.ppuDot));
				ImGui::Text("     CTRL=%02X  MASK=%02X  STATUS=%02X",
					static_cast<unsigned>(debug.ppuControl), static_cast<unsigned>(debug.ppuMask),
					static_cast<unsigned>(debug.ppuStatus));
				if (ImGui::Button(paused ? "Resume" : "Pause")) paused = !paused;
				ImGui::SameLine();
				if (ImGui::Button("Reset")) {
					emulator.Reset();
					frameCount = 0;
				}
				ImGui::SameLine();
				if (ImGui::Button("Step frame") && paused) stepFrameRequested = true;
			}
			ImGui::End();
		}

		if (settingsOpen) {
			ImGui::Begin("Settings", &settingsOpen);
			ImGui::TextWrapped("Settings are stored in the user preferences directory.");
			ImGui::TextWrapped("ROM directory: %s", settings.romDirectory.c_str());
			if (ImGui::Button("Choose ROM directory...")) chooseDirectoryRequested = true;
			bool vsync = settings.vsync;
			if (ImGui::Checkbox("Vertical sync", &vsync)) {
				if (SDL_SetRenderVSync(renderer, vsync ? 1 : 0)) {
					settings.vsync = vsync;
					saveSettings();
				}
				else {
					statusMessage = std::string("Could not set vertical sync: ") + SDL_GetError();
					SDL_Log("%s", statusMessage.c_str());
				}
			}
			ImGui::Separator();
			ImGui::TextUnformatted("Sound");
			if (ImGui::SliderFloat("Volume", &settings.soundVolume, 0.0f, 1.0f, "%.2f")) {
				settings.soundVolume = std::clamp(settings.soundVolume, 0.0f, 1.0f);
				emulator.apu.SetVolume(settings.soundVolume);
				saveSettings();
			}
			if (ImGui::Checkbox("Mute", &settings.soundMuted)) {
				emulator.apu.SetMuted(settings.soundMuted);
				saveSettings();
			}
			const char* channelLabels[] = {"Pulse 1", "Pulse 2", "Triangle", "Noise", "DMC"};
			for (size_t i = 0; i < settings.soundChannels.size(); i++) {
				if (ImGui::Checkbox(channelLabels[i], &settings.soundChannels[i])) {
					emulator.apu.SetChannelEnabled(static_cast<uint8_t>(i), settings.soundChannels[i]);
					saveSettings();
				}
			}
			ImGui::Separator();
			ImGui::TextUnformatted("Keyboard bindings");
			for (size_t i = 0; i < buttonNames.size(); i++) {
				ImGui::Text("%s: %s", buttonNames[i], SDL_GetKeyName(settings.keys[i]));
				ImGui::SameLine();
				if (captureButton == static_cast<int>(i)) {
					ImGui::TextUnformatted("Press a key (Esc cancels)");
				}
				else {
					const std::string buttonLabel = std::string("Change##") + std::to_string(i);
					if (ImGui::Button(buttonLabel.c_str())) captureButton = static_cast<int>(i);
				}
			}
			ImGui::End();
		}

		if (!statusMessage.empty()) {
			ImGui::Begin("Status");
			ImGui::TextWrapped("%s", statusMessage.c_str());
			ImGui::End();
		}

		if (openROMDialogRequested) {
			LaunchOpenROMDialog(window, settings, dialogState);
		}
		if (chooseDirectoryRequested) {
			LaunchChooseDirectoryDialog(window, settings, dialogState);
		}

		ImGui::Render();
		SDL_SetRenderDrawColor(renderer, 25, 28, 34, 255);
		SDL_RenderClear(renderer);
		if (emulator.m_romLoaded &&
			!SDL_UpdateTexture(screenTexture, nullptr, emulator.GetScreenPixels(),
				static_cast<int>(screenWidth * sizeof(Color)))) {
			statusMessage = std::string("Screen texture update failed: ") + SDL_GetError();
			SDL_Log("%s", statusMessage.c_str());
		}
		ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
		SDL_RenderPresent(renderer);
	}

	saveSettings();
	if (audioStream != nullptr) SDL_DestroyAudioStream(audioStream);
	SDL_DestroyTexture(screenTexture);
	ImGui_ImplSDLRenderer3_Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImGui::DestroyContext();
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	SDL_Quit();
	return 0;
}
