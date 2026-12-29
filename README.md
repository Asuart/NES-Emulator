# About
Basic NES emulator. Passes Blargg's CPU test. Can run some games without mapper (MMC1 is present, but not properly implemented). CPU/PPU timing is wrong. APU is not implemented.

## Requirements
The Emulator App uses SDL3 and Dear ImGui, which are included in the repository dependencies. The Emulator Core provides the NES framebuffer rendered by the app.

Run the app with an iNES ROM file path:

```text
EmulatorApp <rom-file>
```