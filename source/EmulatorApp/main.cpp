#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "EmulatorCore/NESEmulator.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <vector>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: EmulatorApp <rom-file>\n";
        return 1;
    }

    std::ifstream romFile(argv[1], std::ios::binary | std::ios::ate);
    if (!romFile) {
        std::cerr << "Could not open ROM file: " << argv[1] << "\n";
        return 1;
    }

    const std::streamoff romSize = romFile.tellg();
    if (romSize <= 0 || static_cast<uint64_t>(romSize) > std::numeric_limits<uint32_t>::max()) {
        std::cerr << "ROM file has an invalid size: " << argv[1] << "\n";
        return 1;
    }

    std::vector<uint8_t> rom(static_cast<size_t>(romSize));
    romFile.seekg(0, std::ios::beg);
    romFile.read(reinterpret_cast<char*>(rom.data()), static_cast<std::streamsize>(rom.size()));
    if (!romFile) {
        std::cerr << "Could not read ROM file: " << argv[1] << "\n";
        return 1;
    }

    NesEmulator emulator;
    if (!emulator.LoadROM(rom.data(), static_cast<uint32_t>(rom.size()))) {
        std::cerr << "Could not load ROM file: " << argv[1] << "\n";
        return 1;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("NES Emulator", 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        SDL_Log("Window creation failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        SDL_Log("Window/Renderer creation failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    ImGui::StyleColorsDark();

    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    static_assert(sizeof(Color) == 3, "Color pixels must be packed RGB bytes.");
    SDL_Texture* texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGB24,
        SDL_TEXTUREACCESS_STREAMING,
        static_cast<int>(screenWidth),
        static_cast<int>(screenHeight)
    );
    if (!texture) {
        SDL_Log("Texture creation failed: %s", SDL_GetError());
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            }
        }

        emulator.Run(29780);
        if (!SDL_UpdateTexture(texture, nullptr, emulator.GetScreenPixels(),
                               static_cast<int>(screenWidth * sizeof(Color)))) {
            SDL_Log("Texture update failed: %s", SDL_GetError());
        }

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

        ImGui::Begin("NES Screen");
        ImGui::Text("Size: %u x %u", screenWidth, screenHeight);
        const ImVec2 available = ImGui::GetContentRegionAvail();
        const float scale = std::min(available.x / screenWidth, available.y / screenHeight);
        const ImVec2 imageSize(screenWidth * scale, screenHeight * scale);
        ImGui::Image((ImTextureID)(intptr_t)texture, imageSize);
        ImGui::End();

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 30, 30, 35, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }

    SDL_DestroyTexture(texture);
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
