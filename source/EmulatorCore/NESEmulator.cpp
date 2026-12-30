#include "NESEmulator.h"

NesEmulator::NesEmulator() 
	: cpu(bus), ppu(bus), apu(bus), io(bus), mmc(new NMAP(bus)),
	bus(*this, cpu, ppu, io, apu, nullptr) {
	bus.mmc = mmc;
	Reset();
}

NesEmulator::~NesEmulator() {
	delete mmc;
}

void NesEmulator::Reset() {
	bus.Reset();
}

void NesEmulator::Run(int32_t cycles) {
	if (!m_romLoaded) return;
	m_cycleAligner += cycles;
	while (m_cycleAligner > 0) {
		uint32_t cpuClocks = cpu.Step();
		const uint32_t nonDMACycles = cpuClocks - cpu.dmaCycles;
		ppu.Step(nonDMACycles);
		apu.Step(nonDMACycles);
		m_cycleAligner -= cpuClocks;
	}
}

bool NesEmulator::LoadROM(const uint8_t* data, const uint32_t size) {
	if (data == nullptr || size < 16 ||
		data[0] != 'N' || data[1] != 'E' || data[2] != 'S' || data[3] != 0x1a) {
		return false;
	}

	const bool nes2 = (data[7] & 0x0c) == 0x08;
	if (nes2 && ((data[8] & 0x0f) != 0 || data[9] != 0)) {
		return false;
	}

	ROMHeader romInfo(size, data);
	const uint64_t trainerSize = romInfo.hasTrainer ? 512 : 0;
	const uint64_t requiredSize = 16 + trainerSize +
		static_cast<uint64_t>(romInfo.PRGROMcount) * prgBankSize +
		static_cast<uint64_t>(romInfo.CHRROMcount) * chrBankSize;
	if (requiredSize > size || romInfo.PRGROMcount == 0 ||
		(romInfo.mapper == 0 && (romInfo.PRGROMcount > 2 || romInfo.CHRROMcount > 1)) ||
		(romInfo.mapper != 0 && romInfo.mapper != 1)) {
		return false;
	}

	bus.romInfo = romInfo;
	bus.romInfo.Print();

	MMC* newMapper = CreateMapper(data + 16 + trainerSize);
	if (newMapper == nullptr) {
		return false;
	}

	delete mmc;
	mmc = newMapper;
	bus.mmc = mmc;

	Reset();

	m_romLoaded = true;
	return m_romLoaded;
}

const Color* NesEmulator::GetScreenPixels() const {
	return ppu.screenTexture.pixels.data();
}

EmulatorDebugState NesEmulator::GetDebugState() const {
	return {
		cpu.clock,
		cpu.pc,
		ppu.currentScanline,
		ppu.currentPixel,
		cpu.ac,
		cpu.x,
		cpu.y,
		cpu.sp,
		cpu.f,
		ppu.ctrl,
		ppu.mask,
		ppu.status,
	};
}

MMC* NesEmulator::CreateMapper(const uint8_t* data) {
	switch (bus.romInfo.mapper) {
	case 1:
		return new MMC1(bus, bus.romInfo, data);
	case 0:
		return new NMAP(bus, bus.romInfo, data);
	default:
		return nullptr;
	}
}