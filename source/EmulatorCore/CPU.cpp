#include "CPU.h"

CPU::CPU(Bus& bus) : bus(bus) {}

void CPU::Reset() {
	f = 0x24;
	ac = x = y = 0;
	sp = 0xfd;
	pc = disasmPC = GetResetAddress();
	clock = 0;
	jammed = false;
	nmiPending = false;
	irqPending = false;
	oamDMAPending = false;
	dmcDMAPending = false;
}

uint16_t CPU::GetResetAddress() {
	return (uint16_t)bus.Read(0xfffc, true) | ((uint16_t)bus.Read(0xfffd, true) << 8);
}

uint16_t CPU::GetNMIAddress() {
	return (uint16_t)bus.Read(0xfffa, true) | ((uint16_t)bus.Read(0xfffb, true) << 8);
}

uint16_t CPU::GetIRQAddress() {
	return (uint16_t)bus.Read(0xfffe, true) | ((uint16_t)bus.Read(0xffff, true) << 8);
}

uint16_t CPU::GetBreakAddress() {
	return (uint16_t)bus.Read(0xfffe, true) | ((uint16_t)bus.Read(0xffff, true) << 8);
}

uint32_t CPU::Step() {
	dmaCycles = 0;
	if (jammed) {
		clock += 2;
		return 2;
	}

	if (nmiPending) {
		NMIException();
		clock += 7;
		return 7;
	}

	if (irqPending && !f_int) {
		IRQException();
		clock += 7;
		return 7;
	}

	if (oamDMAPending) {
		RunOAMDMA(false);
		return stepClock;
	}
	if (dmcDMAPending) {
		RunDMCDMA();
		return stepClock;
	}

	disasmPC = pc;

	opcode = bus.Read(pc++, true);
	stepClock = opcodeTable[opcode].cycles;
	Decode();

	if (disasm) {
		DisasmCurrent();
	}

	if (opcodeTable[opcode].rmw && opcodeTable[opcode].addressing != Opcode::AddressingMode::ACC) {
		bus.Write(address, value);
	}
	Execute();
	if (opcodeTable[opcode].write) {
		WriteBack();
	}
	clock += stepClock;
	if (oamDMAPending && !nmiPending && !irqPending) {
		RunOAMDMA(opcodeTable[opcode].write);
	}
	else if (dmcDMAPending && !nmiPending && !irqPending) {
		RunDMCDMA();
	}
	return stepClock;
}

void CPU::Execute() {
	switch (opcode) {
	case 0x00: BRK(); break;
	case 0x01: ORA(); break;
	case 0x02: KIL(); break;
	case 0x03: SLO(); break;
	case 0x04: DOP(); break;
	case 0x05: ORA(); break;
	case 0x06: ASL(); break;
	case 0x07: SLO(); break;
	case 0x08: PHP(); break;
	case 0x09: ORA(); break;
	case 0x0A: ASL(); break;
	case 0x0B: ANC(); break;
	case 0x0C: TOP(); break;
	case 0x0D: ORA(); break;
	case 0x0E: ASL(); break;
	case 0x0F: SLO(); break;
	case 0x10: BPL(); break;
	case 0x11: ORA(); break;
	case 0x12: KIL(); break;
	case 0x13: SLO(); break;
	case 0x14: DOP(); break;
	case 0x15: ORA(); break;
	case 0x16: ASL(); break;
	case 0x17: SLO(); break;
	case 0x18: CLC(); break;
	case 0x19: ORA(); break;
	case 0x1A: NOP(); break;
	case 0x1B: SLO(); break;
	case 0x1C: TOP(); break;
	case 0x1D: ORA(); break;
	case 0x1E: ASL(); break;
	case 0x1F: SLO(); break;
	case 0x20: JSR(); break;
	case 0x21: AND(); break;
	case 0x22: KIL(); break;
	case 0x23: RLA(); break;
	case 0x24: BIT(); break;
	case 0x25: AND(); break;
	case 0x26: ROL(); break;
	case 0x27: RLA(); break;
	case 0x28: PLP(); break;
	case 0x29: AND(); break;
	case 0x2A: ROL(); break;
	case 0x2B: ANC(); break;
	case 0x2C: BIT(); break;
	case 0x2D: AND(); break;
	case 0x2E: ROL(); break;
	case 0x2F: RLA(); break;
	case 0x30: BMI(); break;
	case 0x31: AND(); break;
	case 0x32: KIL(); break;
	case 0x33: RLA(); break;
	case 0x34: DOP(); break;
	case 0x35: AND(); break;
	case 0x36: ROL(); break;
	case 0x37: RLA(); break;
	case 0x38: SEC(); break;
	case 0x39: AND(); break;
	case 0x3A: NOP(); break;
	case 0x3B: RLA(); break;
	case 0x3C: TOP(); break;
	case 0x3D: AND(); break;
	case 0x3E: ROL(); break;
	case 0x3F: RLA(); break;
	case 0x40: RTI(); break;
	case 0x41: EOR(); break;
	case 0x42: KIL(); break;
	case 0x43: SRE(); break;
	case 0x44: DOP(); break;
	case 0x45: EOR(); break;
	case 0x46: LSR(); break;
	case 0x47: SRE(); break;
	case 0x48: PHA(); break;
	case 0x49: EOR(); break;
	case 0x4A: LSR(); break;
	case 0x4B: ALR(); break;
	case 0x4C: JMP(); break;
	case 0x4D: EOR(); break;
	case 0x4E: LSR(); break;
	case 0x4F: SRE(); break;
	case 0x50: BVC(); break;
	case 0x51: EOR(); break;
	case 0x52: KIL(); break;
	case 0x53: SRE(); break;
	case 0x54: DOP(); break;
	case 0x55: EOR(); break;
	case 0x56: LSR(); break;
	case 0x57: SRE(); break;
	case 0x58: CLI(); break;
	case 0x59: EOR(); break;
	case 0x5A: NOP(); break;
	case 0x5B: SRE(); break;
	case 0x5C: TOP(); break;
	case 0x5D: EOR(); break;
	case 0x5E: LSR(); break;
	case 0x5F: SRE(); break;
	case 0x60: RTS(); break;
	case 0x61: ADC(); break;
	case 0x62: KIL(); break;
	case 0x63: RRA(); break;
	case 0x64: DOP(); break;
	case 0x65: ADC(); break;
	case 0x66: ROR(); break;
	case 0x67: RRA(); break;
	case 0x68: PLA(); break;
	case 0x69: ADC(); break;
	case 0x6A: ROR(); break;
	case 0x6B: ARR(); break;
	case 0x6C: JMP(); break;
	case 0x6D: ADC(); break;
	case 0x6E: ROR(); break;
	case 0x6F: RRA(); break;
	case 0x70: BVS(); break;
	case 0x71: ADC(); break;
	case 0x72: KIL(); break;
	case 0x73: RRA(); break;
	case 0x74: DOP(); break;
	case 0x75: ADC(); break;
	case 0x76: ROR(); break;
	case 0x77: RRA(); break;
	case 0x78: SEI(); break;
	case 0x79: ADC(); break;
	case 0x7A: NOP(); break;
	case 0x7B: RRA(); break;
	case 0x7C: TOP(); break;
	case 0x7D: ADC(); break;
	case 0x7E: ROR(); break;
	case 0x7F: RRA(); break;
	case 0x80: DOP(); break;
	case 0x81: STA(); break;
	case 0x82: DOP(); break;
	case 0x83: SAX(); break;
	case 0x84: STY(); break;
	case 0x85: STA(); break;
	case 0x86: STX(); break;
	case 0x87: SAX(); break;
	case 0x88: DEY(); break;
	case 0x89: DOP(); break;
	case 0x8A: TXA(); break;
	case 0x8B: XAA(); break;
	case 0x8C: STY(); break;
	case 0x8D: STA(); break;
	case 0x8E: STX(); break;
	case 0x8F: SAX(); break;
	case 0x90: BCC(); break;
	case 0x91: STA(); break;
	case 0x92: KIL(); break;
	case 0x93: AXA(); break;
	case 0x94: STY(); break;
	case 0x95: STA(); break;
	case 0x96: STX(); break;
	case 0x97: SAX(); break;
	case 0x98: TYA(); break;
	case 0x99: STA(); break;
	case 0x9A: TXS(); break;
	case 0x9B: XAS(); break;
	case 0x9C: SYA(); break;
	case 0x9D: STA(); break;
	case 0x9E: SXA(); break;
	case 0x9F: AXA(); break;
	case 0xA0: LDY(); break;
	case 0xA1: LDA(); break;
	case 0xA2: LDX(); break;
	case 0xA3: LAX(); break;
	case 0xA4: LDY(); break;
	case 0xA5: LDA(); break;
	case 0xA6: LDX(); break;
	case 0xA7: LAX(); break;
	case 0xA8: TAY(); break;
	case 0xA9: LDA(); break;
	case 0xAA: TAX(); break;
	case 0xAB: ATX(); break;
	case 0xAC: LDY(); break;
	case 0xAD: LDA(); break;
	case 0xAE: LDX(); break;
	case 0xAF: LAX(); break;
	case 0xB0: BCS(); break;
	case 0xB1: LDA(); break;
	case 0xB2: KIL(); break;
	case 0xB3: LAX(); break;
	case 0xB4: LDY(); break;
	case 0xB5: LDA(); break;
	case 0xB6: LDX(); break;
	case 0xB7: LAX(); break;
	case 0xB8: CLV(); break;
	case 0xB9: LDA(); break;
	case 0xBA: TSX(); break;
	case 0xBB: LAR(); break;
	case 0xBC: LDY(); break;
	case 0xBD: LDA(); break;
	case 0xBE: LDX(); break;
	case 0xBF: LAX(); break;
	case 0xC0: CPY(); break;
	case 0xC1: CMP(); break;
	case 0xC2: DOP(); break;
	case 0xC3: DCP(); break;
	case 0xC4: CPY(); break;
	case 0xC5: CMP(); break;
	case 0xC6: DEC(); break;
	case 0xC7: DCP(); break;
	case 0xC8: INY(); break;
	case 0xC9: CMP(); break;
	case 0xCA: DEX(); break;
	case 0xCB: AXS(); break;
	case 0xCC: CPY(); break;
	case 0xCD: CMP(); break;
	case 0xCE: DEC(); break;
	case 0xCF: DCP(); break;
	case 0xD0: BNE(); break;
	case 0xD1: CMP(); break;
	case 0xD2: KIL(); break;
	case 0xD3: DCP(); break;
	case 0xD4: DOP(); break;
	case 0xD5: CMP(); break;
	case 0xD6: DEC(); break;
	case 0xD7: DCP(); break;
	case 0xD8: CLD(); break;
	case 0xD9: CMP(); break;
	case 0xDA: NOP(); break;
	case 0xDB: DCP(); break;
	case 0xDC: TOP(); break;
	case 0xDD: CMP(); break;
	case 0xDE: DEC(); break;
	case 0xDF: DCP(); break;
	case 0xE0: CPX(); break;
	case 0xE1: SBC(); break;
	case 0xE2: DOP(); break;
	case 0xE3: ISC(); break;
	case 0xE4: CPX(); break;
	case 0xE5: SBC(); break;
	case 0xE6: INC(); break;
	case 0xE7: ISC(); break;
	case 0xE8: INX(); break;
	case 0xE9: SBC(); break;
	case 0xEA: NOP(); break;
	case 0xEB: SBC(); break;
	case 0xEC: CPX(); break;
	case 0xED: SBC(); break;
	case 0xEE: INC(); break;
	case 0xEF: ISC(); break;
	case 0xF0: BEQ(); break;
	case 0xF1: SBC(); break;
	case 0xF2: KIL(); break;
	case 0xF3: ISC(); break;
	case 0xF4: DOP(); break;
	case 0xF5: SBC(); break;
	case 0xF6: INC(); break;
	case 0xF7: ISC(); break;
	case 0xF8: SED(); break;
	case 0xF9: SBC(); break;
	case 0xFA: NOP(); break;
	case 0xFB: ISC(); break;
	case 0xFC: TOP(); break;
	case 0xFD: SBC(); break;
	case 0xFE: INC(); break;
	case 0xFF: ISC(); break;
	default: NOP(); break;
	}
}

void CPU::WriteBack() {
	if (opcodeTable[opcode].addressing == Opcode::AddressingMode::ACC) {
		ac = value;
		return;
	}
	bus.Write(address, value);
}

void CPU::RunOAMDMA(bool writeCycle) {
	oamDMAPending = false;
	const uint16_t baseAddress = static_cast<uint16_t>(oamDMAPage) << 8;
	const uint32_t dmaCycles = writeCycle ? 514 : 513;
	for (uint32_t cycle = 0; cycle < dmaCycles; cycle++) {
		if (cycle >= 2 && cycle < 258) {
			const uint16_t index = cycle - 2;
			const uint8_t value = bus.Read(baseAddress + index, true);
			bus.WriteOAM(static_cast<uint8_t>(index), value);
		}
		bus.StepDMACycle();
	}
	this->dmaCycles += dmaCycles;
	clock += dmaCycles;
	stepClock += dmaCycles;
}

void CPU::RunDMCDMA() {
	dmcDMAPending = false;
	const uint32_t dmaCycles = dmcDMADelay + 4;
	for (uint32_t cycle = 0; cycle < dmaCycles; cycle++) {
		if (cycle == dmcDMADelay + 3) {
			const uint8_t value = bus.Read(dmcDMAAddress, true);
			bus.SetDMCSample(value);
		}
		bus.StepDMACycle();
	}
	this->dmaCycles += dmaCycles;
	clock += dmaCycles;
	stepClock += dmaCycles;
}

void CPU::Push8(uint8_t val) {
	bus.Write(0x100 + (uint16_t)sp, val);
	sp--;
}

void CPU::Push16(uint16_t val) {
	bus.Write(0x100 + (uint16_t)sp, (val >> 8) & 0xff);
	sp--;
	bus.Write(0x100 + (uint16_t)sp, val & 0xff);
	sp--;
}

uint8_t CPU::Pull8() {
	sp++;
	return bus.Read(0x100 + (uint16_t)sp);
}

uint16_t CPU::Pull16() {
	sp++;
	uint16_t lsb = bus.Read(0x100 + (uint16_t)sp);
	sp++;
	uint16_t msb = (uint16_t)bus.Read(0x100 + (uint16_t)sp);
	return (msb << 8) | lsb;
}

uint16_t PageWrapAdd(uint16_t address) {
	return ((address & 0xff00) | ((address + 1) & 0xff));
}

void CPU::Decode() {
	uint16_t baseAddress;
	switch (opcodeTable[opcode].addressing) {
	case Opcode::AddressingMode::IMPL:
		break;
	case Opcode::AddressingMode::REL:
		value = bus.Read(pc, true);
		pc++;
		address = pc + (int8_t)value;
		break;
	case Opcode::AddressingMode::IMM:
		value = bus.Read(pc, true);
		pc++;
		break;
	case Opcode::AddressingMode::ZP:
		address = bus.Read(pc, true);
		pc++;
		value = bus.Read(address & 0xff, opcodeTable[opcode].write);
		break;
	case Opcode::AddressingMode::ZPX:
		address = (bus.Read(pc, true) + x) & 0xff;
		pc++;
		value = bus.Read(address & 0xff, opcodeTable[opcode].write);
		break;
	case Opcode::AddressingMode::ZPY:
		address = (bus.Read(pc, true) + y) & 0xff;
		pc++;
		value = bus.Read(address & 0xff, opcodeTable[opcode].write);
		break;
	case Opcode::AddressingMode::ABS:
		address = (uint16_t)bus.Read(pc, true) | ((uint16_t)bus.Read(pc + 1, true) << 8);
		pc += 2;
		value = bus.Read(address, opcodeTable[opcode].write);
		break;
	case Opcode::AddressingMode::ABSX:
		baseAddress = ((uint16_t)bus.Read(pc, true) | ((uint16_t)bus.Read(pc + 1, true) << 8));
		address = baseAddress + x;
		if (opcodeTable[opcode].crossPageCycle && ((address & 0xff00) != (baseAddress & 0xff00))) {
			stepClock++;
		}
		pc += 2;
		value = bus.Read(address, opcodeTable[opcode].write);
		break;
	case Opcode::AddressingMode::ABSY:
		baseAddress = ((uint16_t)bus.Read(pc, true) | ((uint16_t)bus.Read(pc + 1, true) << 8));
		address = baseAddress + y;
		if (opcodeTable[opcode].crossPageCycle && ((address & 0xff00) != (baseAddress & 0xff00))) {
			stepClock++;
		}
		pc += 2;
		value = bus.Read(address, opcodeTable[opcode].write);
		break;
	case Opcode::AddressingMode::ACC:
		value = ac;
		break;
	case Opcode::AddressingMode::IND:
		address = bus.Read(pc, true) | (bus.Read(pc + 1, true) << 8);
		address = (uint16_t)bus.Read(address, true) | ((uint16_t)bus.Read(PageWrapAdd(address), true) << 8);
		pc += 2;
		value = bus.Read(address, opcodeTable[opcode].write);
		break;
	case Opcode::AddressingMode::INDX:
		value = (bus.Read(pc, true) + x);
		pc++;
		address = (uint16_t)bus.Read(value, true) | ((uint16_t)bus.Read((value + 1) & 0xff, true) << 8);
		value = bus.Read(address, opcodeTable[opcode].write);
		break;
	case Opcode::AddressingMode::INDY:
		value = (bus.Read(pc, true));
		pc++;
		baseAddress = ((uint16_t)bus.Read(value, true) | ((uint16_t)bus.Read((value + 1) & 0xff, true) << 8));
		address = baseAddress + y;
		if (opcodeTable[opcode].crossPageCycle && ((address & 0xff00) != (baseAddress & 0xff00))) {
			stepClock++;
		}
		value = bus.Read(address, opcodeTable[opcode].write);
		break;
	default:
		std::cout << "Unsupported addressing mode: "<<(uint8_t)opcodeTable[opcode].addressing << std::endl;
	}
}

void CPU::NMIException() {
	nmiPending = false;
	Push16(pc);
	Push8((f & ~0x10) | 0x20);
	f_int = 1;
	pc = GetNMIAddress();
}

void CPU::RequestNMI() {
	nmiPending = true;
}

void CPU::IRQException() {
	Push16(pc);
	Push8((f & ~0x10) | 0x20);
	f_int = 1;
	pc = GetIRQAddress();
}

void CPU::RequestIRQ() {
	irqPending = true;
}

void CPU::ClearIRQ() {
	irqPending = false;
}

void CPU::RequestOAMDMA(uint8_t page) {
	oamDMAPending = true;
	oamDMAPage = page;
}

void CPU::RequestDMCDMA(uint16_t address, uint8_t delay) {
	dmcDMAPending = true;
	dmcDMAAddress = address;
	dmcDMADelay = delay;
}

void CPU::ADC() {
	uint16_t temp = value + ac + f_carry;
	f_overflow = !((ac ^ value) & 0x80) && ((ac ^ temp) & 0x80);
	ac = temp & 0xff;
	f_carry = temp > 0xff;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::AND() {
	ac &= value;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::ASL() {
	f_carry = value >> 7;
	value = value << 1;
	f_sign = value >> 7;
	f_zero = value == 0;
}

void CPU::Branch(bool condition) {
	if (!condition) return;
	stepClock++;
	if ((pc & 0xff00) != (address & 0xff00)) {
		stepClock++;
	}
	pc = address;
}

void CPU::BCC() {
	Branch(!f_carry);
}

void CPU::BCS() {
	Branch(f_carry);
}

void CPU::BEQ() {
	Branch(f_zero);
}

void CPU::BIT() {
	f_sign = (value >> 7) & 1;
	f_overflow = (value >> 6) & 1;
	f_zero = ((ac & value) == 0);
}

void CPU::BMI() {
	Branch(f_sign);
}

void CPU::BNE() {
	Branch(!f_zero);
}

void CPU::BPL() {
	Branch(!f_sign);
}

void CPU::BRK() {
	Push16(pc);
	f_break = 1;
	f_1 = 1;
	Push8(f);
	f_break = 0;
	f_int = 1;
	pc = GetBreakAddress();
}

void CPU::BVC() {
	Branch(!f_overflow);
}

void CPU::BVS() {
	Branch(f_overflow);
}

void CPU::CLC() {
	f_carry = 0;
}

void CPU::CLD() {
	f_decimal = 0;
}

void CPU::CLI() {
	f_int = 0;
}

void CPU::CLV() {
	f_overflow = 0;
}

void CPU::CMP() {
	uint16_t temp = ac - value;
	f_carry = temp < 0x100;
	f_sign = (temp & 0xff) >> 7;
	f_zero = (temp & 0xff) == 0;
}

void CPU::CPX() {
	uint16_t temp = (uint16_t)x - value;
	f_carry = temp < 0x100;
	f_sign = (temp & 0xff) >> 7;
	f_zero = (temp & 0xff) == 0;
}

void CPU::CPY() {
	uint16_t temp = (uint16_t)y - value;
	f_carry = temp < 0x100;
	f_sign = (temp & 0xff) >> 7;
	f_zero = (temp & 0xff) == 0;
}

void CPU::DEC() {
	value--;
	f_sign = value >> 7;
	f_zero = value == 0;
}

void CPU::DEX() {
	x--;
	f_sign = x >> 7;
	f_zero = x == 0;
}

void CPU::DEY() {
	y--;
	f_sign = y >> 7;
	f_zero = y == 0;
}

void CPU::EOR() {
	ac = ac ^ value;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::INC() {
	value++;
	f_sign = value >> 7;
	f_zero = value == 0;
}

void CPU::INX() {
	x++;
	f_sign = x >> 7;
	f_zero = x == 0;
}

void CPU::INY() {
	y++;
	f_sign = y >> 7;
	f_zero = y == 0;
}

void CPU::JMP() {
	pc = address;
}
void CPU::JSR() {
	Push16(pc - 1);
	pc = address;
}

void CPU::LDA() {
	ac = value;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::LDX() {
	x = value;
	f_sign = x >> 7;
	f_zero = x == 0;
}

void CPU::LDY() {
	y = value;
	f_sign = y >> 7;
	f_zero = y == 0;
}

void CPU::LSR() {
	f_carry = value & 1;
	value = value >> 1;
	f_sign = 0;
	f_zero = value == 0;
}

void CPU::NOP() {}

void CPU::ORA() {
	ac = ac | value;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::PHA() {
	Push8(ac);
}

void CPU::PHP() {
	f_break = 1;
	f_1 = 1;
	Push8(f);
	f_break = 0;
}

void CPU::PLA() {
	ac = Pull8();
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::PLP() {
	uint8_t curBreak = f_break;
	uint8_t cur1 = f_1;
	f = Pull8();
	f_break = curBreak;
	f_1 = cur1;
}

void CPU::ROL() {
	bool carry = value >> 7;
	value <<= 1;
	if (f_carry) value |= 0b1;
	else value &= ~0b1;
	f_carry = carry;
	f_sign = value >> 7;
	f_zero = value == 0;
}

void CPU::ROR() {
	bool carry = value & 1;
	value >>= 1;
	if (f_carry) value |= 0b10000000;
	else value &= ~0b10000000;
	f_carry = carry;
	f_sign = value >> 7;
	f_zero = value == 0;
}

void CPU::RTI() {
	uint8_t curBreak = f_break;
	uint8_t cur1 = f_1;
	f = Pull8();
	f_break = curBreak;
	f_1 = cur1;
	pc = Pull16();
}

void CPU::RTS() {
	pc = Pull16() + 1;
}

void CPU::SBC() {
	uint16_t temp = ac - value - !f_carry;
	f_overflow = ((ac ^ temp) & 0x80) && ((ac ^ value) & 0x80);
	f_carry = temp < 0x100;
	ac = (temp & 0xff);
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::SEC() {
	f_carry = 1;
}

void CPU::SED() {
	f_decimal = 1;
}

void CPU::SEI() {
	f_int = 1;
}

void CPU::STA() {
	value = ac;
}

void CPU::STX() {
	value = x;
}

void CPU::STY() {
	value = y;
}

void CPU::TAX() {
	x = ac;
	f_sign = x >> 7;
	f_zero = x == 0;
}

void CPU::TAY() {
	y = ac;
	f_sign = y >> 7;
	f_zero = y == 0;
}

void CPU::TSX() {
	x = sp;
	f_sign = x >> 7;
	f_zero = x == 0;
}

void CPU::TXA() {
	ac = x;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::TXS() {
	sp = x;
}

void CPU::TYA() {
	ac = y;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

// unofficial
void CPU::DOP() {}

void CPU::ANC() {
	ac = ac & value;
	f_sign = ac >> 7;
	f_zero = ac == 0;
	f_carry = ac >> 7;
}

void CPU::SAX() {
	value = ac & x;
}

void CPU::ARR() {
	ac = ac & value;
	bool carry = ac & 1;
	ac = ac >> 1;
	if (f_carry) ac |= 0b10000000;
	else ac = ac & ~0b10000000;
	switch ((ac & 0b1100000) >> 5) {
	case 0:
		f_carry = 0;
		f_overflow = 0;
		break;
	case 1:
		f_overflow = 1;
		f_carry = 0;
		break;
	case 2:
		f_carry = 1;
		f_overflow = 1;
		break;
	case 3:
		f_carry = 1;
		f_overflow = 0;
		break;
	}
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::ALR() {
	ac = ac & value;
	f_carry = ac & 1;
	ac = ac >> 1;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::ATX() {
	ac = (ac | x) & value;
	x = ac;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::AXA() {
	uint16_t baseAddress = address - y;
	value = ac & x & ((baseAddress >> 8) + 1);
}

void CPU::AXS() {
	uint16_t temp = ac & x;
	temp -= value;
	f_carry = temp < 0x100;
	x = temp & 0xff;
	f_sign = x >> 7;
	f_zero = x == 0;
}

void CPU::DCP() {
	value = (value - 1) & 0xff;
	uint16_t temp = (uint16_t)ac - (uint16_t)value;
	f_carry = temp < 0x100;
	f_sign = (temp & 0xff) >> 7;
	f_zero = (temp & 0xff) == 0;
}

void CPU::ISC() {
	value = (value + 1) & 0xff;
	uint16_t temp = (uint16_t)ac - (uint16_t)value - !f_carry;
	f_sign = (temp & 0xff) >> 7;
	f_zero = (temp & 0xff) == 0;
	f_carry = temp < 0x100;
	f_overflow = ((ac ^ temp) & 0x80) && ((ac ^ value) & 0x80);
	ac = (temp & 0xff);
}

void CPU::KIL() {
	jammed = true;
}

void CPU::LAR() {
	ac = value & sp;
	x = ac;
	sp = ac;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::LAX() {
	f_sign = (value & 0xff) >> 7;
	f_zero = (value & 0xff) == 0;
	ac = value;
	x = value;
}

void CPU::RLA() {
	bool carry = value & 0x80;
	value <<= 1;
	value |= f_carry;
	ac = ac & value;
	f_sign = ac >> 7;
	f_zero = ac == 0;
	f_carry = carry;
}

void CPU::RRA() {
	bool carry = value & 0x01;
	value >>= 1;
	value |= (f_carry << 7);
	f_carry = carry;
	uint16_t temp = value + (uint16_t)ac + f_carry;
	f_carry = temp > 0xff;
	f_sign = (temp & 0xff) >> 7;
	f_zero = (temp & 0xff) == 0;
	f_overflow = !((ac ^ value) & 0x80) && ((ac ^ temp) & 0x80);
	ac = temp & 0xff;
}

void CPU::SLO() {
	f_carry = (value & 0xff) >> 7;
	value <<= 1;
	value &= 0xff;
	ac |= value;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::SRE() {
	f_carry = value & 1;
	value = (value >> 1) & 0x7F;
	ac ^= value;
	f_sign = ac >> 7;
	f_zero = ac == 0;
}

void CPU::SXA() {
	uint16_t baseAddress = address - y;
	value = x & ((baseAddress >> 8) + 1);
}

void CPU::SYA() {
	uint16_t baseAddress = address - x;
	value = y & ((baseAddress >> 8) + 1);
}

void CPU::TOP() {}

void CPU::XAA() {
	TXA();
	AND();
}

void CPU::XAS() {
	uint16_t baseAddress = address - y;
	uint8_t highMask = (baseAddress >> 8) + 1;
	sp = x & highMask;
	value = ac & x & highMask;
}

void CPU::DisasmCurrent() {
	std::cout << std::hex << "0x" << disasmPC << ": (0x" <<(int32_t)opcode << ") " << opcodeTable[opcode].name << " 0x" << address;
	std::cout << " A: " << (int32_t)ac << " X: " << (int32_t)x << " Y: " << (int32_t)y;
	std::cout << " P: " << (int32_t)f << " SP: " << (int32_t)sp;
	std::cout << "\n";
}
