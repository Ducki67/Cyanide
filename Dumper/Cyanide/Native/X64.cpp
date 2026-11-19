#include "Cyanide/Native/X64.h"

namespace X64
{
	enum EImm : uint8_t
	{
		I_None,
		I_B,
		I_W,
		I_Z,
		I_V,
		I_WB,
		I_Rel8,
		I_Rel32,
		I_Moffs,
		I_Grp3,
	};

	struct FOpInfo
	{
		bool bModRM;
		EImm Imm;
		bool bValid;
	};

	static FOpInfo OneByte(uint8_t Op)
	{
		if (Op < 0x40)
		{
			const uint8_t Low = Op & 0x7;

			if (Low < 4)
				return { true, I_None, true };

			if (Low == 4)
				return { false, I_B, true };

			if (Low == 5)
				return { false, I_Z, true };

			return { false, I_None, false };
		}

		if (Op >= 0x50 && Op <= 0x5F)
			return { false, I_None, true };

		if (Op >= 0x70 && Op <= 0x7F)
			return { false, I_Rel8, true };

		if (Op >= 0x84 && Op <= 0x8F)
			return { true, I_None, true };

		if (Op >= 0x90 && Op <= 0x9F)
			return { false, I_None, Op != 0x9A };

		if (Op >= 0xA0 && Op <= 0xA3)
			return { false, I_Moffs, true };

		if (Op >= 0xB0 && Op <= 0xB7)
			return { false, I_B, true };

		if (Op >= 0xB8 && Op <= 0xBF)
			return { false, I_V, true };

		if (Op >= 0xD8 && Op <= 0xDF)
			return { true, I_None, true };

		switch (Op)
		{
		case 0x63: return { true, I_None, true };
		case 0x68: return { false, I_Z, true };
		case 0x69: return { true, I_Z, true };
		case 0x6A: return { false, I_B, true };
		case 0x6B: return { true, I_B, true };
		case 0x6C: case 0x6D: case 0x6E: case 0x6F: return { false, I_None, true };
		case 0x80: return { true, I_B, true };
		case 0x81: return { true, I_Z, true };
		case 0x83: return { true, I_B, true };
		case 0xA4: case 0xA5: case 0xA6: case 0xA7: return { false, I_None, true };
		case 0xA8: return { false, I_B, true };
		case 0xA9: return { false, I_Z, true };
		case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF: return { false, I_None, true };
		case 0xC0: case 0xC1: return { true, I_B, true };
		case 0xC2: return { false, I_W, true };
		case 0xC3: return { false, I_None, true };
		case 0xC6: return { true, I_B, true };
		case 0xC7: return { true, I_Z, true };
		case 0xC8: return { false, I_WB, true };
		case 0xC9: return { false, I_None, true };
		case 0xCA: return { false, I_W, true };
		case 0xCB: case 0xCC: return { false, I_None, true };
		case 0xCD: return { false, I_B, true };
		case 0xCF: return { false, I_None, true };
		case 0xD0: case 0xD1: case 0xD2: case 0xD3: return { true, I_None, true };
		case 0xD7: return { false, I_None, true };
		case 0xE0: case 0xE1: case 0xE2: case 0xE3: return { false, I_Rel8, true };
		case 0xE4: case 0xE5: case 0xE6: case 0xE7: return { false, I_B, true };
		case 0xE8: case 0xE9: return { false, I_Rel32, true };
		case 0xEB: return { false, I_Rel8, true };
		case 0xEC: case 0xED: case 0xEE: case 0xEF: return { false, I_None, true };
		case 0xF1: case 0xF4: case 0xF5: return { false, I_None, true };
		case 0xF6: case 0xF7: return { true, I_Grp3, true };
		case 0xF8: case 0xF9: case 0xFA: case 0xFB: case 0xFC: case 0xFD: return { false, I_None, true };
		case 0xFE: case 0xFF: return { true, I_None, true };
		default: return { false, I_None, false };
		}
	}

	static FOpInfo TwoByte(uint8_t Op)
	{
		if (Op >= 0x80 && Op <= 0x8F)
			return { false, I_Rel32, true };

		if (Op >= 0xC8 && Op <= 0xCF)
			return { false, I_None, true };

		switch (Op)
		{
		case 0x05: case 0x06: case 0x07: case 0x08: case 0x09: case 0x0B: case 0x0E:
		case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x35: case 0x37:
		case 0x77: case 0xA0: case 0xA1: case 0xA2: case 0xA8: case 0xA9: case 0xAA:
			return { false, I_None, true };
		case 0x0F:
			return { true, I_B, true };
		case 0x70: case 0x71: case 0x72: case 0x73:
		case 0xA4: case 0xAC: case 0xBA: case 0xC2: case 0xC4: case 0xC5: case 0xC6:
			return { true, I_B, true };
		case 0x04: case 0x0A: case 0x0C: case 0x24: case 0x25: case 0x26: case 0x27: case 0x36:
		case 0x39: case 0x3B: case 0x3C: case 0x3D: case 0x3E: case 0x3F: case 0x7A: case 0x7B:
			return { false, I_None, false };
		default:
			return { true, I_None, true };
		}
	}

	static uint8_t ImmSize(EImm Imm, bool bOpSize16, bool bRexW, bool bAddr32)
	{
		switch (Imm)
		{
		case I_B: case I_Rel8: return 1;
		case I_W: return 2;
		case I_WB: return 3;
		case I_Z: return bOpSize16 ? 2 : 4;
		case I_V: return bRexW ? 8 : (bOpSize16 ? 2 : 4);
		case I_Rel32: return 4;
		case I_Moffs: return bAddr32 ? 4 : 8;
		default: return 0;
		}
	}

	bool Decode(const uint8_t* Code, FInsn& Out)
	{
		Out = FInsn{};

		const uint8_t* P = Code;
		bool bOpSize16 = false;
		bool bAddr32 = false;

		for (int i = 0; i < 14; i++)
		{
			const uint8_t B = *P;

			if (B == 0x66) bOpSize16 = true;
			else if (B == 0x67) bAddr32 = true;
			else if (B != 0xF0 && B != 0xF2 && B != 0xF3 && B != 0x2E && B != 0x36 && B != 0x3E && B != 0x26 && B != 0x64 && B != 0x65)
				break;

			P++;
		}

		if ((*P & 0xF0) == 0x40)
			Out.Rex = *P++;

		const bool bRexW = (Out.Rex & 0x8) != 0;
		uint8_t ExtR = (Out.Rex >> 2) & 1, ExtX = (Out.Rex >> 1) & 1, ExtB = Out.Rex & 1;
		Out.bW = bRexW;
		Out.bOpSize16 = bOpSize16;

		FOpInfo Info{};
		uint8_t Map = 0;
		bool bVex = false;
		uint8_t Op = *P++;

		if (Op == 0xC4 || Op == 0xC5 || Op == 0x62)
		{
			bVex = true;

			ExtR = (~P[0] >> 7) & 1;

			if (Op == 0xC5)
			{
				ExtX = 0;
				ExtB = 0;
				Map = 1;
				P += 1;
			}
			else if (Op == 0xC4)
			{
				ExtX = (~P[0] >> 6) & 1;
				ExtB = (~P[0] >> 5) & 1;
				Out.bW = (P[1] >> 7) & 1;
				Map = P[0] & 0x1F;
				P += 2;
			}
			else
			{
				ExtX = (~P[0] >> 6) & 1;
				ExtB = (~P[0] >> 5) & 1;
				Out.bW = (P[1] >> 7) & 1;
				Map = P[0] & 0x7;
				P += 3;
			}

			Out.bVex = true;

			Op = *P++;

			if (Map == 1)
			{
				Info = TwoByte(Op);
				Info.bModRM = Op != 0x77;

				if (Info.Imm != I_B)
					Info.Imm = I_None;
			}
			else
			{
				Info = { true, Map == 3 ? I_B : I_None, true };
			}

			Info.bValid = true;
		}
		else if (Op == 0x0F)
		{
			const uint8_t Next = *P++;

			if (Next == 0x38)
			{
				Map = 2;
				Op = *P++;
				Info = { true, I_None, true };
			}
			else if (Next == 0x3A)
			{
				Map = 3;
				Op = *P++;
				Info = { true, I_B, true };
			}
			else
			{
				Map = 1;
				Op = Next;
				Info = TwoByte(Op);
			}
		}
		else
		{
			Info = OneByte(Op);
		}

		if (!Info.bValid)
			return false;

		Out.Map = Map;
		Out.Opcode = Op;

		if (Info.bModRM)
		{
			const uint8_t ModRM = *P++;
			Out.bHasModRM = true;
			Out.Mod = ModRM >> 6;
			Out.Reg = (ModRM >> 3) & 0x7;
			Out.Rm = ModRM & 0x7;
			Out.RegFull = Out.Reg | (ExtR << 3);
			Out.RmFull = Out.Rm | (ExtB << 3);
			Out.BaseFull = Out.RmFull;

			if (Out.Mod != 3)
			{
				if (Out.Rm == 4)
				{
					const uint8_t Sib = *P++;
					Out.bHasSib = true;
					Out.SibBase = Sib & 0x7;
					Out.BaseFull = Out.SibBase | (ExtB << 3);
					Out.IndexFull = ((Sib >> 3) & 0x7) | (ExtX << 3);
					Out.bHasIndex = Out.IndexFull != 4;

					if (Out.SibBase == 5 && Out.Mod == 0)
					{
						Out.Disp = *reinterpret_cast<const int32_t*>(P);
						P += 4;
					}
				}
				else if (Out.Mod == 0 && Out.Rm == 5)
				{
					Out.bRipRelative = true;
					Out.Disp = *reinterpret_cast<const int32_t*>(P);
					P += 4;
				}

				if (Out.Mod == 1)
				{
					Out.Disp = *reinterpret_cast<const int8_t*>(P);
					P += 1;
				}
				else if (Out.Mod == 2)
				{
					Out.Disp = *reinterpret_cast<const int32_t*>(P);
					P += 4;
				}
			}
		}

		EImm Imm = Info.Imm;

		if (Imm == I_Grp3)
			Imm = Out.Reg < 2 ? (Op == 0xF6 ? I_B : I_Z) : I_None;

		const uint8_t ImmBytes = ImmSize(Imm, bOpSize16, bRexW, bAddr32);
		const uint8_t* ImmPtr = P;
		P += ImmBytes;

		Out.ImmBytes = ImmBytes;

		switch (ImmBytes)
		{
		case 1: Out.Imm = *reinterpret_cast<const int8_t*>(ImmPtr); break;
		case 2: Out.Imm = *reinterpret_cast<const int16_t*>(ImmPtr); break;
		case 3: Out.Imm = *reinterpret_cast<const int16_t*>(ImmPtr); break;
		case 4: Out.Imm = *reinterpret_cast<const int32_t*>(ImmPtr); break;
		case 8: Out.Imm = *reinterpret_cast<const int64_t*>(ImmPtr); break;
		default: break;
		}

		if (!Info.bModRM)
			Out.RmFull = (Op & 0x7) | (ExtB << 3);

		const ptrdiff_t Length = P - Code;

		if (Length <= 0 || Length > 15)
			return false;

		Out.Length = static_cast<uint8_t>(Length);

		const uintptr_t Next = reinterpret_cast<uintptr_t>(P);

		if (Map == 0)
		{
			if (Op == 0xE8)
			{
				Out.Flow = EFlow::Call;
				Out.Target = Next + *reinterpret_cast<const int32_t*>(ImmPtr);
			}
			else if (Op == 0xE9)
			{
				Out.Flow = EFlow::Jmp;
				Out.Target = Next + *reinterpret_cast<const int32_t*>(ImmPtr);
			}
			else if (Op == 0xEB)
			{
				Out.Flow = EFlow::Jmp;
				Out.Target = Next + *reinterpret_cast<const int8_t*>(ImmPtr);
			}
			else if ((Op >= 0x70 && Op <= 0x7F) || (Op >= 0xE0 && Op <= 0xE3))
			{
				Out.Flow = EFlow::Jcc;
				Out.Target = Next + *reinterpret_cast<const int8_t*>(ImmPtr);
			}
			else if (Op == 0xC3 || Op == 0xC2)
			{
				Out.Flow = EFlow::Ret;
			}
			else if (Op == 0xCC)
			{
				Out.Flow = EFlow::Int3;
			}
			else if (Op == 0xFF && (Out.Reg == 2 || Out.Reg == 4))
			{
				Out.Flow = Out.Reg == 2 ? EFlow::CallIndirect : EFlow::JmpIndirect;

				if (Out.bRipRelative)
					Out.Target = Next + Out.Disp;
			}
		}
		else if (Map == 1 && !bVex && Op >= 0x80 && Op <= 0x8F)
		{
			Out.Flow = EFlow::Jcc;
			Out.Target = Next + *reinterpret_cast<const int32_t*>(ImmPtr);
		}

		return true;
	}
}
