#pragma once
#include "Globals.h"
#include "Bus.h"

#include <array>
#include <mutex>

class APU {
public:
	struct {
		union {
			struct {
				uint8_t volume : 4;
				uint8_t constantVolume : 1;
				uint8_t envelopeLoop : 1;
				uint8_t duty : 2;
			};
			uint8_t byte0;
		};
		union {
			struct {
				uint8_t shift : 3;
				uint8_t negate : 1;
				uint8_t period : 3;
				uint8_t enabled : 1;
			};
			uint8_t sweep;
		};
		uint8_t timerLow;
		union {
			struct {
				uint8_t timerHigh : 3;
				uint8_t lengthCounterLoad : 5;
			};
			uint8_t byte3;
		};
	} pulse1, pulse2;

	struct {
		union {
			struct {
				uint8_t linearCounterLoad : 7;
				uint8_t linearCounterControl : 1;
			};
			uint8_t byte0;
		};
		uint8_t unused;
		uint8_t timerLow;
		union {
			struct {
				uint8_t timerHigh : 3;
				uint8_t lengthCounterLoad : 5;
			};
			uint8_t byte3;
		};
	} triangle;

	struct {
		union {
			struct {
				uint8_t volume : 4;
				uint8_t constantVolume : 1;
				uint8_t envelopeLoop : 1;
				uint8_t unused0 : 2;
			};
			uint8_t byte0;
		};
		uint8_t unused;
		union {
			struct {
				uint8_t period : 4;
				uint8_t unused1 : 3;
				uint8_t loopNoise : 1;
			};
			uint8_t byte2;
		};
		union {
			struct {
				uint8_t unused2 : 3;
				uint8_t lengthCounterLoad : 5;
			};
			uint8_t byte3;
		};
	} noise;

	struct {
		union {
			struct {
				uint8_t frequency : 4;
				uint8_t unused0 : 2;
				uint8_t loop : 1;
				uint8_t irqEnable : 1;
			};
			uint8_t byte0;
		};
		union {
			struct {
				uint8_t loadCounter : 7;
				uint8_t unused1 : 1;
			};
			uint8_t byte1;
		};
		uint8_t sampleAddress;
		uint8_t sampleLength;
	} dmc;

	union {
		struct {
			uint8_t frameCounterUnused : 6;
			uint8_t irqInhibit : 1;
			uint8_t mode : 1;
		};
		uint8_t frameCounter;
	};

	APU(Bus& bus);

	void Reset();
	void Step(uint32_t cpuCycles);
	uint8_t Read(uint16_t address, bool fetch);
	void Write(uint16_t address, uint8_t value);

	void SetVolume(float volume);
	void SetMuted(bool muted);
	void SetChannelEnabled(uint8_t channel, bool enabled);
	void PopSamples(float* output, size_t count);
	void SetDMCSample(uint8_t value);

private:
	enum Channel : uint8_t { Pulse1 = 0, Pulse2, Triangle, Noise, DMC };

	struct PulseState {
		uint16_t timer = 0;
		uint16_t period = 0;
		uint8_t dutyStep = 0;
		uint8_t lengthCounter = 0;
		uint8_t envelopeDivider = 0;
		uint8_t envelopeVolume = 0;
		bool envelopeStart = false;
		uint8_t sweepDivider = 0;
		bool sweepReload = false;
	};

	struct TriangleState {
		uint16_t timer = 0;
		uint16_t period = 0;
		uint8_t sequenceStep = 0;
		uint8_t lengthCounter = 0;
		uint8_t linearCounter = 0;
		uint8_t linearReload = 0;
		bool linearReloadFlag = false;
	};

	struct NoiseState {
		uint16_t timer = 0;
		uint16_t period = 0;
		uint16_t shiftRegister = 1;
		uint8_t lengthCounter = 0;
		uint8_t envelopeDivider = 0;
		uint8_t envelopeVolume = 0;
		bool envelopeStart = false;
	};

	struct DMCState {
		uint16_t timer = 0;
		uint16_t period = 0;
		uint16_t currentAddress = 0xC000;
		uint16_t remaining = 0;
		uint8_t sampleBuffer = 0;
		uint8_t bitsRemaining = 8;
		uint8_t shiftRegister = 0;
		bool sampleBufferFilled = false;
	};

	static constexpr std::array<uint8_t, 32> lengthTable = {
		10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14,
		12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30
	};
	static constexpr std::array<uint16_t, 16> noisePeriodTable = {
		4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068
	};
	static constexpr std::array<uint16_t, 16> dmcPeriodTable = {
		428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54
	};
	static constexpr std::array<uint8_t, 32> triangleSequence = {
		15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
		0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
	};
	static constexpr std::array<std::array<uint8_t, 8>, 4> dutySequences = {{
		{{0,1,0,0,0,0,0,0}},
		{{0,1,1,0,0,0,0,0}},
		{{0,1,1,1,1,0,0,0}},
		{{1,1,1,1,1,1,1,0}}
	}};

	const double cpuClockRatio = 0.5;
	const double sampleRate = 48000.0;
	const double cpuRate = 1789773.0;
	const size_t audioBufferSize = 8192;

	Bus& bus;
	uint64_t clock = 0;
	double clockAligner = 0;
	uint32_t frameClock = 0;
	double audioAccumulator = 0;
	bool frameInterrupt = false;
	bool dmcInterrupt = false;
	bool dmcActive = false;
	bool apuGetCycle = true;
	float volume = 1.0f;
	bool muted = false;
	std::array<bool, 5> channelsEnabled = {true, true, true, true, true};

	PulseState pulse1State, pulse2State;
	TriangleState triangleState;
	NoiseState noiseState;
	DMCState dmcState;
	std::array<float, 8192> audioBuffer{};
	size_t audioRead = 0;
	size_t audioWrite = 0;
	size_t audioQueued = 0;
	std::mutex audioMutex;

	void ClockQuarterFrame();
	void ClockHalfFrame();
	void ClockAPU();
	void ClockFrameCounter();
	void ClockPulse(PulseState& state, uint8_t byte0);
	void ClockEnvelope(uint8_t& divider, uint8_t& volume, bool& start, uint8_t control);
	void ClockSweep(PulseState& state, uint8_t sweep, bool pulse1Channel);
	void ClockTriangle();
	void ClockNoise();
	void ClockDMC();
	void FetchDMCSample();
	void RequestFrameIRQ();
	void RequestDMCIRQ();
	void UpdateIRQLine();
	void GenerateSample();
	void PushSample(float sample);
	uint8_t PulseOutput(const PulseState& state, uint8_t byte0) const;
	uint8_t TriangleOutput() const;
	uint8_t NoiseOutput() const;
	uint8_t DMCOutput() const;
};
