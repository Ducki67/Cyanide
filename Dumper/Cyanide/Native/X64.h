#pragma once

#include <cstdint>

namespace X64
{
	enum class EFlow : uint8_t
	{
		None,
		Call,
		Jmp,
		Jcc,
		CallIndirect,
		JmpIndirect,
		Ret,
		Int3,
	};

	struct FInsn
	{
		uint8_t Length = 0;
		uint8_t Map = 0;
		uint8_t Opcode = 0;
		uint8_t Rex = 0;

		bool bHasModRM = false;
		uint8_t Mod = 0;
		uint8_t Reg = 0;
		uint8_t Rm = 0;
		bool bHasSib = false;
		uint8_t SibBase = 0;
		bool bRipRelative = false;
		int32_t Disp = 0;

		EFlow Flow = EFlow::None;
		uintptr_t Target = 0;
	};

	bool Decode(const uint8_t* Code, FInsn& Out);
}
