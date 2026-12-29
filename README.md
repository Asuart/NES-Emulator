# About
Basic NES emulator. Passes Blargg's CPU test. Can run some games without mapper (MMC1 is present, but not properly implemented). CPU/PPU timing is wrong. APU is not implemented.

## Emulator App
The Emulator App uses SDL3 and Dear ImGui, included in the repository dependencies. Start it with no arguments to browse ROMs in `roms/`, or pass a ROM file path to open one directly:

```text
EmulatorApp [rom-file]
```

Use **Settings** to choose a ROM directory, rebind keyboard controls, and toggle vertical sync. These settings and the window layout are stored in the user's application preferences directory, independently of the build directory. The **Debugger** window shows CPU/PPU state and supports pausing, resetting, and advancing one frame at a time.