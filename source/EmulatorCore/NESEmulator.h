#pragma once
#include "Globals.h"
#include "NMAP.h"
#include "MMC1.h"
#include "Bus.h"
#include "CPU.h"
#include "PPU.h"
#include "IO.h"
#include "APU.h"

struct EmulatorDebugState {
	uint64_t cpuCycles;
	uint16_t programCounter;
	uint16_t ppuScanline;
	uint16_t ppuDot;
	uint8_t accumulator;
	uint8_t x;
	uint8_t y;
	uint8_t stackPointer;
	uint8_t status;
	uint8_t ppuControl;
	uint8_t ppuMask;
	uint8_t ppuStatus;
};

class NesEmulator {
public:
	Bus bus;
	CPU cpu;
	PPU ppu;
	IO io;
	APU apu;
	MMC* mmc;

	bool m_romLoaded = false;
	int32_t m_cycleAligner = 0;

	NesEmulator();
	~NesEmulator();

	void Reset();
	void Run(int32_t cycles);
	bool LoadROM(const uint8_t* data, const uint32_t size);
	const Color* GetScreenPixels() const;
	EmulatorDebugState GetDebugState() const;
private:

	MMC* CreateMapper(const uint8_t* data);
};

