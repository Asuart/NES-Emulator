#include "APU.h"

#include <algorithm>
#include <cmath>

APU::APU(Bus& bus) : bus(bus) {}

void APU::Reset() {
	clock = 0;
	clockAligner = 0;
	frameClock = 0;
	audioAccumulator = 0;
	frameInterrupt = false;
	dmcInterrupt = false;
	dmcActive = false;
	pulse1State = {};
	pulse2State = {};
	triangleState = {};
	noiseState = {};
	dmcState = {};
	audioRead = audioWrite = audioQueued = 0;
	audioBuffer.fill(0);
	pulse1 = {};
	pulse2 = {};
	triangle = {};
	noise = {};
	dmc = {};
	frameCounter = 0;
	UpdateIRQLine();
}

void APU::Step(uint32_t cpuCycles) {
	for (uint32_t i = 0; i < cpuCycles; i++) {
		frameClock++;
		ClockFrameCounter();
		clockAligner += cpuClockRatio;
		if (clockAligner >= 1.0) {
			clockAligner -= 1.0;
			clock++;
			ClockAPU();
			apuGetCycle = !apuGetCycle;
		}
		audioAccumulator += sampleRate / cpuRate;
		while (audioAccumulator >= 1.0) {
			audioAccumulator -= 1.0;
			GenerateSample();
		}
	}
}

uint8_t APU::Read(uint16_t address, bool fetch) {
	uint8_t result = 0;
	switch (address) {
	case 0x4000: return pulse1.byte0;
	case 0x4001: return pulse1.sweep;
	case 0x4002: return pulse1.timerLow;
	case 0x4003: return pulse1.byte3;
	case 0x4004: return pulse2.byte0;
	case 0x4005: return pulse2.sweep;
	case 0x4006: return pulse2.timerLow;
	case 0x4007: return pulse2.byte3;
	case 0x4008: return triangle.byte0;
	case 0x4009: return triangle.unused;
	case 0x400a: return triangle.timerLow;
	case 0x400b: return triangle.byte3;
	case 0x400c: return noise.byte0;
	case 0x400d: return noise.unused;
	case 0x400e: return noise.byte2;
	case 0x400f: return noise.byte3;
	case 0x4010: return dmc.byte0;
	case 0x4011: return dmc.byte1;
	case 0x4012: return dmc.sampleAddress;
	case 0x4013: return dmc.sampleLength;
	case 0x4015:
		result = (dmcInterrupt << 7) | (frameInterrupt << 6) |
			((noiseState.lengthCounter > 0) << 3) |
			((triangleState.lengthCounter > 0) << 2) |
			((pulse2State.lengthCounter > 0) << 1) |
			(pulse1State.lengthCounter > 0);
		if (!fetch) {
			frameInterrupt = false;
			dmcInterrupt = false;
			UpdateIRQLine();
		}
		return result;
	case 0x4017: return frameCounter;
	}
	return 0;
}

void APU::Write(uint16_t address, uint8_t value) {
	switch (address) {
	case 0x4000:
		pulse1.byte0 = value;
		break;
	case 0x4001:
		pulse1.sweep = value;
		pulse1State.sweepReload = true;
		break;
	case 0x4002:
		pulse1.timerLow = value;
		pulse1State.period = (pulse1.timerHigh << 8) | pulse1.timerLow;
		break;
	case 0x4003:
		pulse1.byte3 = value;
		pulse1State.period = (pulse1.timerHigh << 8) | pulse1.timerLow;
		pulse1State.lengthCounter = lengthTable[(value >> 3) & 0x1f];
		pulse1State.envelopeStart = true;
		pulse1State.dutyStep = 0;
		break;
	case 0x4004:
		pulse2.byte0 = value;
		break;
	case 0x4005:
		pulse2.sweep = value;
		pulse2State.sweepReload = true;
		break;
	case 0x4006:
		pulse2.timerLow = value;
		pulse2State.period = (pulse2.timerHigh << 8) | pulse2.timerLow;
		break;
	case 0x4007:
		pulse2.byte3 = value;
		pulse2State.period = (pulse2.timerHigh << 8) | pulse2.timerLow;
		pulse2State.lengthCounter = lengthTable[(value >> 3) & 0x1f];
		pulse2State.envelopeStart = true;
		pulse2State.dutyStep = 0;
		break;
	case 0x4008:
		triangle.byte0 = value;
		triangleState.linearReload = triangle.linearCounterLoad;
		triangleState.linearReloadFlag = true;
		break;
	case 0x400a:
		triangle.timerLow = value;
		triangleState.period = (triangle.timerHigh << 8) | triangle.timerLow;
		break;
	case 0x400b:
		triangle.byte3 = value;
		triangleState.period = (triangle.timerHigh << 8) | triangle.timerLow;
		triangleState.lengthCounter = lengthTable[(value >> 3) & 0x1f];
		triangleState.linearReloadFlag = true;
		triangleState.sequenceStep = 0;
		break;
	case 0x400c:
		noise.byte0 = value;
		break;
	case 0x400e:
		noise.byte2 = value;
		noiseState.period = noisePeriodTable[noise.period];
		break;
	case 0x400f:
		noise.byte3 = value;
		noiseState.lengthCounter = lengthTable[(value >> 3) & 0x1f];
		noiseState.envelopeStart = true;
		break;
	case 0x4010:
		dmc.byte0 = value;
		if (!dmc.irqEnable) {
			dmcInterrupt = false;
			UpdateIRQLine();
		}
		dmcState.period = dmcPeriodTable[dmc.frequency];
		break;
	case 0x4011:
		dmc.byte1 = value & 0x7f;
		break;
	case 0x4012:
		dmc.sampleAddress = value;
		break;
	case 0x4013:
		dmc.sampleLength = value;
		break;
	case 0x4015:
		if (value & 1) {
			if (pulse1State.lengthCounter == 0) pulse1State.lengthCounter = 0;
		}
		else pulse1State.lengthCounter = 0;
		if (value & 2) {
			if (pulse2State.lengthCounter == 0) pulse2State.lengthCounter = 0;
		}
		else pulse2State.lengthCounter = 0;
		if (value & 4) {
			if (triangleState.lengthCounter == 0) triangleState.lengthCounter = 0;
		}
		else triangleState.lengthCounter = 0;
		if (value & 8) {
			if (noiseState.lengthCounter == 0) noiseState.lengthCounter = 0;
		}
		else noiseState.lengthCounter = 0;
		if (value & 0x10) {
			if (!dmcActive) {
				dmcActive = true;
				dmcState.currentAddress = 0xC000 | (dmc.sampleAddress << 6);
				dmcState.remaining = (dmc.sampleLength << 4) | 1;
				dmcState.bitsRemaining = 0;
				dmcState.sampleBufferFilled = false;
				bus.RequestDMCDMA(dmcState.currentAddress, apuGetCycle ? 4 : 3);
			}
		}
		else {
			dmcActive = false;
			dmcState.remaining = 0;
		}
		break;
	case 0x4017:
		frameCounter = value;
		frameClock = 0;
		if (irqInhibit) {
			frameInterrupt = false;
			UpdateIRQLine();
		}
		if (mode) {
			ClockQuarterFrame();
			ClockHalfFrame();
		}
		break;
	}
}

void APU::SetVolume(float value) {
	volume = std::clamp(value, 0.0f, 1.0f);
}

void APU::SetMuted(bool value) {
	muted = value;
}

void APU::SetChannelEnabled(uint8_t channel, bool enabled) {
	if (channel < channelsEnabled.size()) channelsEnabled[channel] = enabled;
}

void APU::PopSamples(float* output, size_t count) {
	std::lock_guard<std::mutex> lock(audioMutex);
	for (size_t i = 0; i < count; i++) {
		if (audioQueued == 0) {
			output[i] = 0;
			continue;
		}
		output[i] = audioBuffer[audioRead];
		audioRead = (audioRead + 1) % audioBufferSize;
		audioQueued--;
	}
}

void APU::SetDMCSample(uint8_t value) {
	dmcState.sampleBuffer = value;
	dmcState.sampleBufferFilled = true;
	dmcState.currentAddress = dmcState.currentAddress == 0xffff
		? 0x8000 : dmcState.currentAddress + 1;
	dmcState.remaining--;
	if (dmcState.remaining == 0) {
		if (dmc.loop) {
			dmcState.currentAddress = 0xC000 | (dmc.sampleAddress << 6);
			dmcState.remaining = (dmc.sampleLength << 4) | 1;
		}
		else {
			dmcActive = false;
			if (dmc.irqEnable) RequestDMCIRQ();
		}
	}
}

void APU::ClockQuarterFrame() {
	ClockEnvelope(pulse1State.envelopeDivider, pulse1State.envelopeVolume,
		pulse1State.envelopeStart, pulse1.byte0);
	ClockEnvelope(pulse2State.envelopeDivider, pulse2State.envelopeVolume,
		pulse2State.envelopeStart, pulse2.byte0);
	ClockEnvelope(noiseState.envelopeDivider, noiseState.envelopeVolume,
		noiseState.envelopeStart, noise.byte0);
	if (triangleState.linearReloadFlag) {
		triangleState.linearCounter = triangleState.linearReload;
	}
	else if (triangleState.linearCounter > 0) {
		triangleState.linearCounter--;
	}
	if (!triangle.linearCounterControl) triangleState.linearReloadFlag = false;
}

void APU::ClockHalfFrame() {
	if (pulse1State.lengthCounter > 0 && !pulse1.envelopeLoop) pulse1State.lengthCounter--;
	if (pulse2State.lengthCounter > 0 && !pulse2.envelopeLoop) pulse2State.lengthCounter--;
	if (triangleState.lengthCounter > 0 && !triangle.linearCounterControl) triangleState.lengthCounter--;
	if (noiseState.lengthCounter > 0 && !noise.envelopeLoop) noiseState.lengthCounter--;
	ClockSweep(pulse1State, pulse1.sweep, true);
	ClockSweep(pulse2State, pulse2.sweep, false);
}

void APU::ClockAPU() {
	ClockPulse(pulse1State, pulse1.byte0);
	ClockPulse(pulse2State, pulse2.byte0);
	ClockTriangle();
	ClockNoise();
	ClockDMC();
}

void APU::ClockFrameCounter() {
	if (!mode) {
		if (frameClock == 7457) ClockQuarterFrame();
		else if (frameClock == 14913) {
			ClockQuarterFrame();
			ClockHalfFrame();
		}
		else if (frameClock == 22371) ClockQuarterFrame();
		else if (frameClock == 29829) {
			ClockQuarterFrame();
			ClockHalfFrame();
			if (!irqInhibit) RequestFrameIRQ();
			frameClock = 0;
		}
	}
	else {
		if (frameClock == 7457) ClockQuarterFrame();
		else if (frameClock == 14913) {
			ClockQuarterFrame();
			ClockHalfFrame();
		}
		else if (frameClock == 22371) ClockQuarterFrame();
		else if (frameClock == 29829) {
			ClockQuarterFrame();
			ClockHalfFrame();
		}
		else if (frameClock == 37281) {
			ClockQuarterFrame();
			frameClock = 0;
		}
	}
}

void APU::ClockPulse(PulseState& state, uint8_t byte0) {
	if (state.timer == 0) {
		state.timer = state.period;
		state.dutyStep = (state.dutyStep + 1) & 7;
	}
	else state.timer--;
	(void)byte0;
}

void APU::ClockEnvelope(uint8_t& divider, uint8_t& volumeValue, bool& start, uint8_t control) {
	const uint8_t period = control & 0x0f;
	if (start) {
		start = false;
		volumeValue = 15;
		divider = period;
		return;
	}
	if (divider == 0) {
		divider = period;
		if (volumeValue > 0) volumeValue--;
		else if ((control & 0x20) != 0) volumeValue = 15;
	}
	else divider--;
}

void APU::ClockSweep(PulseState& state, uint8_t sweep, bool pulse1Channel) {
	const uint8_t shift = sweep & 7;
	const bool negate = (sweep & 8) != 0;
	const uint8_t period = (sweep >> 4) & 7;
	const bool enabled = (sweep & 0x80) != 0;
	if (state.sweepReload) {
		state.sweepDivider = period;
		state.sweepReload = false;
	}
	else if (state.sweepDivider == 0) {
		state.sweepDivider = period;
		if (enabled && shift > 0) {
			const uint16_t change = state.period >> shift;
			const int32_t target = negate
				? static_cast<int32_t>(state.period) - change - (pulse1Channel ? 0 : 1)
				: static_cast<int32_t>(state.period) + change;
			if (target >= 8 && target <= 0x7ff) state.period = target;
		}
	}
	else state.sweepDivider--;
}

void APU::ClockTriangle() {
	if (triangleState.timer == 0) {
		triangleState.timer = triangleState.period;
		if (triangleState.lengthCounter > 0 && triangleState.linearCounter > 0) {
			triangleState.sequenceStep = (triangleState.sequenceStep + 1) & 31;
		}
	}
	else triangleState.timer--;
}

void APU::ClockNoise() {
	if (noiseState.timer == 0) {
		noiseState.timer = noiseState.period;
		const bool shortMode = (noise.byte2 & 0x80) != 0;
		const uint16_t feedback = (noiseState.shiftRegister & 1) ^
			((noiseState.shiftRegister >> (shortMode ? 6 : 1)) & 1);
		noiseState.shiftRegister = (noiseState.shiftRegister >> 1) | (feedback << 14);
	}
	else noiseState.timer--;
}

void APU::ClockDMC() {
	if (dmcState.timer == 0) {
		dmcState.timer = dmcState.period;
		if (dmcState.bitsRemaining == 0) {
			if (dmcState.sampleBufferFilled) {
				dmcState.shiftRegister = dmcState.sampleBuffer;
				dmcState.sampleBufferFilled = false;
				dmcState.bitsRemaining = 8;
				FetchDMCSample();
			}
			else {
				dmcState.shiftRegister = 0;
				dmcState.bitsRemaining = 8;
			}
		}
		if (dmcState.bitsRemaining > 0) {
			const uint8_t bit = dmcState.shiftRegister & 1;
			dmcState.shiftRegister >>= 1;
			dmcState.bitsRemaining--;
			if (bit) {
				if ((dmc.byte1 & 0x7f) <= 125) dmc.byte1 = (dmc.byte1 & 0x80) | ((dmc.byte1 & 0x7f) + 2);
			}
			else if ((dmc.byte1 & 0x7f) >= 2) dmc.byte1 = (dmc.byte1 & 0x80) | ((dmc.byte1 & 0x7f) - 2);
		}
	}
	else dmcState.timer--;
}

void APU::FetchDMCSample() {
	if (!dmcActive || dmcState.remaining == 0) return;
	bus.RequestDMCDMA(dmcState.currentAddress);
}

void APU::RequestFrameIRQ() {
	frameInterrupt = true;
	UpdateIRQLine();
}

void APU::RequestDMCIRQ() {
	dmcInterrupt = true;
	UpdateIRQLine();
}

void APU::UpdateIRQLine() {
	if (frameInterrupt || dmcInterrupt) bus.TriggerIRQ();
	else bus.ClearIRQ();
}

void APU::GenerateSample() {
	const uint8_t pulse1Output = channelsEnabled[Pulse1] ? PulseOutput(pulse1State, pulse1.byte0) : 0;
	const uint8_t pulse2Output = channelsEnabled[Pulse2] ? PulseOutput(pulse2State, pulse2.byte0) : 0;
	const uint8_t triangleOutput = channelsEnabled[Triangle] ? TriangleOutput() : 0;
	const uint8_t noiseOutput = channelsEnabled[Noise] ? NoiseOutput() : 0;
	const uint8_t dmcOutput = channelsEnabled[DMC] ? DMCOutput() : 0;
	const double pulseMix = 95.88 / (8128.0 / (pulse1Output + pulse2Output) + 100.0);
	const double tndMix = 159.79 / (1.0 /
		(triangleOutput / 8227.0 + noiseOutput / 12241.0 + dmcOutput / 22638.0) + 100.0);
	float sample = static_cast<float>((pulseMix + tndMix) * volume);
	if (muted) sample = 0;
	PushSample(sample);
}

void APU::PushSample(float sample) {
	std::lock_guard<std::mutex> lock(audioMutex);
	if (audioQueued >= audioBufferSize) return;
	audioBuffer[audioWrite] = sample;
	audioWrite = (audioWrite + 1) % audioBufferSize;
	audioQueued++;
}

uint8_t APU::PulseOutput(const PulseState& state, uint8_t byte0) const {
	if (state.lengthCounter == 0 || state.period < 8) return 0;
	const uint8_t duty = (byte0 >> 6) & 3;
	if (!dutySequences[duty][state.dutyStep]) return 0;
	if ((byte0 & 0x10) != 0) return byte0 & 0x0f;
	return state.envelopeVolume;
}

uint8_t APU::TriangleOutput() const {
	if (triangleState.lengthCounter == 0 || triangleState.linearCounter == 0) return 0;
	return triangleSequence[triangleState.sequenceStep];
}

uint8_t APU::NoiseOutput() const {
	if (noiseState.lengthCounter == 0 || (noiseState.shiftRegister & 1) != 0) return 0;
	if ((noise.byte0 & 0x10) != 0) return noise.byte0 & 0x0f;
	return noiseState.envelopeVolume;
}

uint8_t APU::DMCOutput() const {
	return dmc.byte1 & 0x7f;
}
