#pragma once
#include "Globals.h"
#include "Bus.h"
#include "PPU.h"

class Bus;

class CPU {
public:
	uint64_t clock;
	uint32_t stepClock;
	uint32_t dmaCycles = 0;

	CPU(Bus& bus);

	void Reset();
	uint32_t Step();
	void NMIException();
	void IRQException();
	void RequestNMI();
	void RequestIRQ();
	void ClearIRQ();
	void RequestOAMDMA(uint8_t page);
	void RequestDMCDMA(uint16_t address, uint8_t delay = 4);

private:
	struct Opcode {
		enum class AddressingMode { IMPL = 0, REL, IMM, ZP, ZPX, ZPY, ABS, ABSX, ABSY, INDX, INDY, ACC, IND };

		AddressingMode addressing;
		const char* name;
		uint8_t cycles;
		bool write;
		bool crossPageCycle;
		bool rmw;

	};

	Bus& bus;

	union {
		uint8_t f;
		struct {
			uint8_t f_carry : 1;
			uint8_t f_zero : 1;
			uint8_t f_int : 1;
			uint8_t f_decimal : 1;
			uint8_t f_break : 1;
			uint8_t f_1 : 1;
			uint8_t f_overflow : 1;
			uint8_t f_sign : 1;
		};
	};

	uint8_t ac, x, y, sp;
	uint16_t pc, disasmPC;

	uint8_t opcode;
	uint8_t value;
	uint16_t address;
	bool jammed = false;
	bool nmiPending = false;
	bool irqPending = false;
	bool oamDMAPending = false;
	bool dmcDMAPending = false;
	uint8_t oamDMAPage = 0;
	uint16_t dmcDMAAddress = 0;
	uint8_t dmcDMADelay = 4;

	bool disasm = false;

	void Decode();
	void Execute();
	void WriteBack();
	void RunOAMDMA(bool writeCycle);
	void RunDMCDMA();
	void Branch(bool condition);

	uint16_t GetResetAddress();
	uint16_t GetNMIAddress();
	uint16_t GetIRQAddress();
	uint16_t GetBreakAddress();

	void Push8(uint8_t val);
	void Push16(uint16_t val);
	uint8_t Pull8();
	uint16_t Pull16();

	void DisasmCurrent();

	// official
	void ADC();
	void AND();
	void ASL();
	void BCC();
	void BCS();
	void BEQ();
	void BIT();
	void BMI();
	void BNE();
	void BPL();
	void BRK();
	void BVC();
	void BVS();
	void CLC();
	void CLD();
	void CLI();
	void CLV();
	void CMP();
	void CPX();
	void CPY();
	void DEC();
	void DEX();
	void DEY();
	void EOR();
	void INC();
	void INX();
	void INY();
	void JMP();
	void JSR();
	void LDA();
	void LDX();
	void LDY();
	void LSR();
	void NOP();
	void ORA();
	void PHA();
	void PHP();
	void PLA();
	void PLP();
	void ROL();
	void ROR();
	void RTI();
	void RTS();
	void SBC();
	void SEC();
	void SED();
	void SEI();
	void STA();
	void STX();
	void STY();
	void TAX();
	void TAY();
	void TSX();
	void TXA();
	void TXS();
	void TYA();

	//unofficial
	void DOP();
	void ANC();
	void SAX();
	void ARR();
	void ALR();
	void ATX();
	void AXA();
	void AXS();
	void DCP();
	void ISC();
	void KIL();
	void LAR();
	void LAX();
	void RLA();
	void RRA();
	void SLO();
	void SRE();
	void SXA();
	void SYA();
	void TOP();
	void XAA();
	void XAS();

	friend class NesEmulator;

	static constexpr std::array<Opcode, 0x100> opcodeTable = {
		Opcode{Opcode::AddressingMode::IMM, "BRK", 7},
		Opcode{Opcode::AddressingMode::INDX, "ORA", 6},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDX, "SLO", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "DOP", 3},
		Opcode{Opcode::AddressingMode::ZP, "ORA", 3},
		Opcode{Opcode::AddressingMode::ZP, "ASL", 5, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "SLO", 5, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "PHP", 3},
		Opcode{Opcode::AddressingMode::IMM, "ORA", 2},
		Opcode{Opcode::AddressingMode::ACC, "ASL", 2, true, false, true},
		Opcode{Opcode::AddressingMode::IMM, "ANC", 2},
		Opcode{Opcode::AddressingMode::ABS, "TOP", 4},
		Opcode{Opcode::AddressingMode::ABS, "ORA", 4},
		Opcode{Opcode::AddressingMode::ABS, "ASL", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ABS, "SLO", 6, true, false, true},

		Opcode{Opcode::AddressingMode::REL, "BPL", 2, false, true},
		Opcode{Opcode::AddressingMode::INDY, "ORA", 5, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDY, "SLO", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "DOP", 4},
		Opcode{Opcode::AddressingMode::ZPX, "ORA", 4},
		Opcode{Opcode::AddressingMode::ZPX, "ASL", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "SLO", 6, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "CLC", 2},
		Opcode{Opcode::AddressingMode::ABSY, "ORA", 4, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "NOP", 2},
		Opcode{Opcode::AddressingMode::ABSY, "SLO", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "TOP", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "ORA", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "ASL", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "SLO", 7, true, false, true},

		Opcode{Opcode::AddressingMode::ABS, "JSR", 6},
		Opcode{Opcode::AddressingMode::INDX, "AND", 6},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDX, "RLA", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "BIT", 3},
		Opcode{Opcode::AddressingMode::ZP, "AND", 3},
		Opcode{Opcode::AddressingMode::ZP, "ROL", 5, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "RLA", 5, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "PLP", 4},
		Opcode{Opcode::AddressingMode::IMM, "AND", 2},
		Opcode{Opcode::AddressingMode::ACC, "ROL", 2, true, false, true},
		Opcode{Opcode::AddressingMode::IMM, "ANC", 2},
		Opcode{Opcode::AddressingMode::ABS, "BIT", 4},
		Opcode{Opcode::AddressingMode::ABS, "AND", 4},
		Opcode{Opcode::AddressingMode::ABS, "ROL", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ABS, "RLA", 6, true, false, true},

		Opcode{Opcode::AddressingMode::REL, "BMI", 2, false, true},
		Opcode{Opcode::AddressingMode::INDY, "AND", 5, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDY, "RLA", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "DOP", 4},
		Opcode{Opcode::AddressingMode::ZPX, "AND", 4},
		Opcode{Opcode::AddressingMode::ZPX, "ROL", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "RLA", 6, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "SEC", 2},
		Opcode{Opcode::AddressingMode::ABSY, "AND", 4, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "NOP", 2},
		Opcode{Opcode::AddressingMode::ABSY, "RLA", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "TOP", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "AND", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "ROL", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "RLA", 7, true, false, true},

		Opcode{Opcode::AddressingMode::IMPL, "RTI", 6},
		Opcode{Opcode::AddressingMode::INDX, "EOR", 6},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDX, "SRE", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "DOP", 3},
		Opcode{Opcode::AddressingMode::ZP, "EOR", 3},
		Opcode{Opcode::AddressingMode::ZP, "LSR", 5, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "SRE", 5, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "PHA", 3},
		Opcode{Opcode::AddressingMode::IMM, "EOR", 2},
		Opcode{Opcode::AddressingMode::ACC, "LSR", 2, true, false, true},
		Opcode{Opcode::AddressingMode::IMM, "ALR", 2},
		Opcode{Opcode::AddressingMode::ABS, "JMP", 3},
		Opcode{Opcode::AddressingMode::ABS, "EOR", 4},
		Opcode{Opcode::AddressingMode::ABS, "LSR", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ABS, "SRE", 6, true, false, true},

		Opcode{Opcode::AddressingMode::REL, "BVC", 2, false, true},
		Opcode{Opcode::AddressingMode::INDY, "EOR", 5, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDY, "SRE", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "DOP", 4},
		Opcode{Opcode::AddressingMode::ZPX, "EOR", 4},
		Opcode{Opcode::AddressingMode::ZPX, "LSR", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "SRE", 6, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "CLI", 2},
		Opcode{Opcode::AddressingMode::ABSY, "EOR", 4, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "NOP", 2},
		Opcode{Opcode::AddressingMode::ABSY, "SRE", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "TOP", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "EOR", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "LSR", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "SRE", 7, true, false, true},

		Opcode{Opcode::AddressingMode::IMPL, "RTS", 6},
		Opcode{Opcode::AddressingMode::INDX, "ADC", 6},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDX, "RRA", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "DOP", 3},
		Opcode{Opcode::AddressingMode::ZP, "ADC", 3},
		Opcode{Opcode::AddressingMode::ZP, "ROR", 5, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "RRA", 5, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "PLA", 4},
		Opcode{Opcode::AddressingMode::IMM, "ADC", 2},
		Opcode{Opcode::AddressingMode::ACC, "ROR", 2, true, false, true},
		Opcode{Opcode::AddressingMode::IMM, "ARR", 2},
		Opcode{Opcode::AddressingMode::IND, "JMP", 5},
		Opcode{Opcode::AddressingMode::ABS, "ADC", 4},
		Opcode{Opcode::AddressingMode::ABS, "ROR", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ABS, "RRA", 6, true, false, true},

		Opcode{Opcode::AddressingMode::REL, "BVS", 2, false, true},
		Opcode{Opcode::AddressingMode::INDY, "ADC", 5, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDY, "RRA", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "DOP", 4},
		Opcode{Opcode::AddressingMode::ZPX, "ADC", 4},
		Opcode{Opcode::AddressingMode::ZPX, "ROR", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "RRA", 6, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "SEI", 2},
		Opcode{Opcode::AddressingMode::ABSY, "ADC", 4, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "NOP", 2},
		Opcode{Opcode::AddressingMode::ABSY, "RRA", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "TOP", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "ADC", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "ROR", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "RRA", 7, true, false, true},

		Opcode{Opcode::AddressingMode::IMM, "DOP", 2},
		Opcode{Opcode::AddressingMode::INDX, "STA", 6, true},
		Opcode{Opcode::AddressingMode::IMM, "DOP", 2},
		Opcode{Opcode::AddressingMode::INDX, "SAX", 6, true},
		Opcode{Opcode::AddressingMode::ZP, "STY", 3, true},
		Opcode{Opcode::AddressingMode::ZP, "STA", 3, true},
		Opcode{Opcode::AddressingMode::ZP, "STX", 3, true},
		Opcode{Opcode::AddressingMode::ZP, "SAX", 3, true},
		Opcode{Opcode::AddressingMode::IMPL, "DEY", 2},
		Opcode{Opcode::AddressingMode::IMM, "DOP", 2},
		Opcode{Opcode::AddressingMode::IMPL, "TXA", 2},
		Opcode{Opcode::AddressingMode::IMM, "XAA", 2},
		Opcode{Opcode::AddressingMode::ABS, "STY", 4, true},
		Opcode{Opcode::AddressingMode::ABS, "STA", 4, true},
		Opcode{Opcode::AddressingMode::ABS, "STX", 4, true},
		Opcode{Opcode::AddressingMode::ABS, "SAX", 4, true},

		Opcode{Opcode::AddressingMode::REL, "BCC", 2, false, true},
		Opcode{Opcode::AddressingMode::INDY, "STA", 6, true},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDY, "AXA", 6},
		Opcode{Opcode::AddressingMode::ZPX, "STY", 4, true},
		Opcode{Opcode::AddressingMode::ZPX, "STA", 4, true},
		Opcode{Opcode::AddressingMode::ZPY, "STX", 4, true},
		Opcode{Opcode::AddressingMode::ZPY, "SAX", 4, true},
		Opcode{Opcode::AddressingMode::IMPL, "TYA", 2},
		Opcode{Opcode::AddressingMode::ABSY, "STA", 5, true},
		Opcode{Opcode::AddressingMode::IMPL, "TXS", 2},
		Opcode{Opcode::AddressingMode::ABSY, "XAS", 5, true},
		Opcode{Opcode::AddressingMode::ABSX, "SYA", 5, true},
		Opcode{Opcode::AddressingMode::ABSX, "STA", 5, true},
		Opcode{Opcode::AddressingMode::ABSY, "SXA", 5, true},
		Opcode{Opcode::AddressingMode::ABSY, "AXA", 5},

		Opcode{Opcode::AddressingMode::IMM, "LDY", 2},
		Opcode{Opcode::AddressingMode::INDX, "LDA", 6},
		Opcode{Opcode::AddressingMode::IMM, "LDX", 2},
		Opcode{Opcode::AddressingMode::INDX, "LAX", 6},
		Opcode{Opcode::AddressingMode::ZP, "LDY", 3},
		Opcode{Opcode::AddressingMode::ZP, "LDA", 3},
		Opcode{Opcode::AddressingMode::ZP, "LDX", 3},
		Opcode{Opcode::AddressingMode::ZP, "LAX", 3},
		Opcode{Opcode::AddressingMode::IMPL, "TAY", 2},
		Opcode{Opcode::AddressingMode::IMM, "LDA", 2},
		Opcode{Opcode::AddressingMode::IMPL, "TAX", 2},
		Opcode{Opcode::AddressingMode::IMM, "ATX", 2},
		Opcode{Opcode::AddressingMode::ABS, "LDY", 4},
		Opcode{Opcode::AddressingMode::ABS, "LDA", 4},
		Opcode{Opcode::AddressingMode::ABS, "LDX", 4},
		Opcode{Opcode::AddressingMode::ABS, "LAX", 4},

		Opcode{Opcode::AddressingMode::REL, "BCS", 2, false, true},
		Opcode{Opcode::AddressingMode::INDY, "LDA", 5, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDY, "LAX", 5, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "LDY", 4},
		Opcode{Opcode::AddressingMode::ZPX, "LDA", 4},
		Opcode{Opcode::AddressingMode::ZPY, "LDX", 4},
		Opcode{Opcode::AddressingMode::ZPY, "LAX", 4},
		Opcode{Opcode::AddressingMode::IMPL, "CLV", 2},
		Opcode{Opcode::AddressingMode::ABSY, "LDA", 4, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "TSX", 2},
		Opcode{Opcode::AddressingMode::ABSY, "LAR", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "LDY", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "LDA", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSY, "LDX", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSY, "LAX", 4, false, true},

		Opcode{Opcode::AddressingMode::IMM, "CPY", 2},
		Opcode{Opcode::AddressingMode::INDX, "CMP", 6},
		Opcode{Opcode::AddressingMode::IMM, "DOP", 2},
		Opcode{Opcode::AddressingMode::INDX, "DCP", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "CPY", 3},
		Opcode{Opcode::AddressingMode::ZP, "CMP", 3},
		Opcode{Opcode::AddressingMode::ZP, "DEC", 5, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "DCP", 5, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "INY", 2},
		Opcode{Opcode::AddressingMode::IMM, "CMP", 2},
		Opcode{Opcode::AddressingMode::IMPL, "DEX", 2},
		Opcode{Opcode::AddressingMode::IMM, "AXS", 2},
		Opcode{Opcode::AddressingMode::ABS, "CPY", 4},
		Opcode{Opcode::AddressingMode::ABS, "CMP", 4},
		Opcode{Opcode::AddressingMode::ABS, "DEC", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ABS, "DCP", 6, true, false, true},

		Opcode{Opcode::AddressingMode::REL, "BNE", 2, false, true},
		Opcode{Opcode::AddressingMode::INDY, "CMP", 5, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDY, "DCP", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "DOP", 4},
		Opcode{Opcode::AddressingMode::ZPX, "CMP", 4},
		Opcode{Opcode::AddressingMode::ZPX, "DEC", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "DCP", 6, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "CLD", 2},
		Opcode{Opcode::AddressingMode::ABSY, "CMP", 4, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "NOP", 2},
		Opcode{Opcode::AddressingMode::ABSY, "DCP", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "TOP", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "CMP", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "DEC", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "DCP", 7, true, false, true},

		Opcode{Opcode::AddressingMode::IMM, "CPX", 2},
		Opcode{Opcode::AddressingMode::INDX, "SBC", 6},
		Opcode{Opcode::AddressingMode::IMM, "DOP", 2},
		Opcode{Opcode::AddressingMode::INDX, "ISC", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "CPX", 3},
		Opcode{Opcode::AddressingMode::ZP, "SBC", 3},
		Opcode{Opcode::AddressingMode::ZP, "INC", 5, true, false, true},
		Opcode{Opcode::AddressingMode::ZP, "ISC", 5, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "INX", 2},
		Opcode{Opcode::AddressingMode::IMM, "SBC", 2},
		Opcode{Opcode::AddressingMode::IMPL, "NOP", 2},
		Opcode{Opcode::AddressingMode::IMM, "SBC", 2},
		Opcode{Opcode::AddressingMode::ABS, "CPX", 4},
		Opcode{Opcode::AddressingMode::ABS, "SBC", 4},
		Opcode{Opcode::AddressingMode::ABS, "INC", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ABS, "ISC", 6, true, false, true},

		Opcode{Opcode::AddressingMode::REL, "BEQ", 2, false, true},
		Opcode{Opcode::AddressingMode::INDY, "SBC", 5, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "KIL", 2},
		Opcode{Opcode::AddressingMode::INDY, "ISC", 8, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "DOP", 4},
		Opcode{Opcode::AddressingMode::ZPX, "SBC", 4},
		Opcode{Opcode::AddressingMode::ZPX, "INC", 6, true, false, true},
		Opcode{Opcode::AddressingMode::ZPX, "ISC", 6, true, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "SED", 2},
		Opcode{Opcode::AddressingMode::ABSY, "SBC", 4, false, true},
		Opcode{Opcode::AddressingMode::IMPL, "NOP", 2},
		Opcode{Opcode::AddressingMode::ABSY, "ISC", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "TOP", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "SBC", 4, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "INC", 7, true, false, true},
		Opcode{Opcode::AddressingMode::ABSX, "ISC", 7, true, false, true},
	};
};

