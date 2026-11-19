#include <Windows.h>

#include <unordered_map>
#include <string>

#include "Cyanide/Fortnite/AutoDetect/Lifter.h"
#include "Cyanide/Native/X64.h"

namespace Lifter
{
	using namespace FortCrypto;

	constexpr int MaxOps = 4;
	constexpr int MaxAge = 16;

	struct FTrack
	{
		bool bActive;
		uint8_t Width;
		bool bRip;
		int64_t Source;
		int NumOps;
		bool bOverflow;
		int Age;
		FOp Ops[MaxOps];
	};

	struct FConst
	{
		bool bValid;
		uint64_t Value;
	};

	struct FRaw
	{
		uint8_t Width;
		bool bRip;
		int64_t Source;
		FOp Ops[MaxOps];
	};

	struct FOut
	{
		uint32_t Num;
		FRaw Items[512];
	};

	struct FState
	{
		FTrack Regs[16];
		FConst Consts[16];
	};

	static uint64_t Mask(uint8_t Width)
	{
		return Width == 8 ? ~0ull : 0xFFFFFFFFull;
	}

	static void Push(FTrack& T, EOp Kind, uint64_t Value)
	{
		Value &= Mask(T.Width);

		if (Kind == EOp::Sub)
		{
			Kind = EOp::Add;
			Value = (0 - Value) & Mask(T.Width);
		}

		if (Kind == EOp::Add && Value == 0)
			return;

		if (Kind == EOp::Ror)
		{
			Value &= (T.Width * 8) - 1;

			if (Value == 0)
				return;
		}

		if (T.NumOps > 0)
		{
			FOp& Last = T.Ops[T.NumOps - 1];

			if (Last.Kind == Kind && (Kind == EOp::Add || Kind == EOp::Xor))
			{
				Last.Value = Kind == EOp::Add ? ((Last.Value + Value) & Mask(T.Width)) : (Last.Value ^ Value);

				if (Last.Value == 0)
					T.NumOps--;

				return;
			}

			if (Last.Kind == EOp::Ror && Kind == EOp::Ror)
			{
				Last.Value = (Last.Value + Value) & ((T.Width * 8) - 1);

				if (Last.Value == 0)
					T.NumOps--;

				return;
			}

			if ((Last.Kind == EOp::Not && Kind == EOp::Not) || (Last.Kind == EOp::Neg && Kind == EOp::Neg))
			{
				T.NumOps--;
				return;
			}
		}

		if (T.NumOps >= MaxOps)
		{
			T.bOverflow = true;
			return;
		}

		T.Ops[T.NumOps++] = { Kind, Value };
	}

	static bool IsKeyed(const FTrack& T)
	{
		for (int i = 0; i < T.NumOps; i++)
		{
			const FOp& Op = T.Ops[i];

			if (Op.Kind != EOp::Xor && Op.Kind != EOp::Add)
				continue;

			const uint64_t V = Op.Value & 0xFFFFFFFFull;

			if (V >= 0x10000 && V <= 0xFFFF0000ull)
				return true;
		}

		return false;
	}

	static void Finish(FTrack& T, FOut& Out)
	{
		if (T.bActive && !T.bOverflow && T.NumOps > 0 && IsKeyed(T) && Out.Num < std::size(Out.Items))
		{
			FRaw& R = Out.Items[Out.Num++];
			R.Width = T.Width;
			R.bRip = T.bRip;
			R.Source = T.Source;

			for (int i = 0; i < MaxOps; i++)
				R.Ops[i] = i < T.NumOps ? T.Ops[i] : FOp{};
		}

		T.bActive = false;
	}

	static void Copy(FState& S, uint8_t Dst, uint8_t Src, uint8_t Width, FOut& Out)
	{
		if (Dst == Src)
		{
			S.Regs[Dst].Width = Width;
			return;
		}

		Finish(S.Regs[Dst], Out);
		S.Regs[Dst] = S.Regs[Src];
		S.Regs[Dst].Width = Width;
		S.Regs[Dst].Age = 0;
	}

	static bool Mentions(const X64::FInsn& I, uint8_t Reg)
	{
		if (I.bHasModRM)
		{
			if (I.RegFull == Reg)
				return true;

			if (I.Mod == 3)
				return I.RmFull == Reg;

			if (!I.bRipRelative && I.BaseFull == Reg)
				return true;

			if (I.bHasIndex && I.IndexFull == Reg)
				return true;

			return false;
		}

		return I.RmFull == Reg && ((I.Opcode >= 0x50 && I.Opcode <= 0x5F) || (I.Opcode >= 0x90 && I.Opcode <= 0x97) || (I.Opcode >= 0xB0 && I.Opcode <= 0xBF));
	}

	static bool IsReadOnly(const X64::FInsn& I)
	{
		if (I.Map != 0)
			return false;

		switch (I.Opcode)
		{
		case 0x38: case 0x39: case 0x3A: case 0x3B: case 0x84: case 0x85: case 0xA8: case 0xA9:
			return true;
		case 0x80: case 0x81: case 0x83:
			return I.Reg == 7;
		case 0xF6: case 0xF7:
			return I.Reg == 0;
		case 0x88: case 0x89:
			return I.Mod != 3;
		default:
			return I.Opcode >= 0x50 && I.Opcode <= 0x57;
		}
	}

	static uint8_t OpWidth(const X64::FInsn& I)
	{
		return I.bW ? 8 : (I.bOpSize16 ? 2 : 4);
	}

	static bool HandleTracked(FState& S, const X64::FInsn& I, FOut& Out)
	{
		const uint8_t W = OpWidth(I);

		if (I.Map == 0 && I.bHasModRM && I.Mod == 3)
		{
			const uint8_t Rm = I.RmFull;
			FTrack& T = S.Regs[Rm];
			const bool bUnary = I.Opcode == 0x81 || I.Opcode == 0x83 || I.Opcode == 0xC1 || I.Opcode == 0xD1 || I.Opcode == 0xF7 || I.Opcode == 0xFF;

			if (bUnary && T.bActive && W >= 4)
				T.Width = W;

			if ((I.Opcode == 0x81 || I.Opcode == 0x83) && T.bActive && W >= 4)
			{
				if (I.Reg == 0) { Push(T, EOp::Add, static_cast<uint64_t>(I.Imm)); return true; }
				if (I.Reg == 5) { Push(T, EOp::Sub, static_cast<uint64_t>(I.Imm)); return true; }
				if (I.Reg == 6) { Push(T, EOp::Xor, static_cast<uint64_t>(I.Imm)); return true; }
				return false;
			}

			if ((I.Opcode == 0xC1 || I.Opcode == 0xD1) && T.bActive && W >= 4 && (I.Reg == 0 || I.Reg == 1))
			{
				const uint64_t Count = I.Opcode == 0xD1 ? 1 : (static_cast<uint64_t>(I.Imm) & 0xFF);
				Push(T, EOp::Ror, I.Reg == 1 ? Count : (T.Width * 8 - (Count & (T.Width * 8 - 1))));
				return true;
			}

			if (I.Opcode == 0xF7 && T.bActive && W >= 4 && (I.Reg == 2 || I.Reg == 3))
			{
				Push(T, I.Reg == 2 ? EOp::Not : EOp::Neg, 0);
				return true;
			}

			if (I.Opcode == 0xFF && T.bActive && W >= 4 && (I.Reg == 0 || I.Reg == 1))
			{
				Push(T, I.Reg == 0 ? EOp::Add : EOp::Sub, 1);
				return true;
			}

			if ((I.Opcode == 0x8B || I.Opcode == 0x89) && W >= 4)
			{
				const uint8_t Dst = I.Opcode == 0x8B ? I.RegFull : I.RmFull;
				const uint8_t Src = I.Opcode == 0x8B ? I.RmFull : I.RegFull;

				if (S.Regs[Src].bActive)
				{
					Copy(S, Dst, Src, W, Out);
					S.Consts[Dst].bValid = false;
					return true;
				}

				return false;
			}

			if (I.Opcode == 0x31 || I.Opcode == 0x33 || I.Opcode == 0x01 || I.Opcode == 0x03 || I.Opcode == 0x29 || I.Opcode == 0x2B)
			{
				const bool bDstIsRm = I.Opcode == 0x31 || I.Opcode == 0x01 || I.Opcode == 0x29;
				const uint8_t Dst = bDstIsRm ? I.RmFull : I.RegFull;
				const uint8_t Src = bDstIsRm ? I.RegFull : I.RmFull;
				FTrack& D = S.Regs[Dst];

				if (D.bActive && Src != Dst && S.Consts[Src].bValid && W >= 4)
				{
					const EOp Kind = (I.Opcode == 0x31 || I.Opcode == 0x33) ? EOp::Xor : ((I.Opcode == 0x01 || I.Opcode == 0x03) ? EOp::Add : EOp::Sub);
					D.Width = W;
					Push(D, Kind, S.Consts[Src].Value);
					return true;
				}

				return false;
			}
		}

		if (I.Map == 0 && !I.bHasModRM && (I.Opcode == 0x05 || I.Opcode == 0x2D || I.Opcode == 0x35) && S.Regs[0].bActive && W >= 4)
		{
			Push(S.Regs[0], I.Opcode == 0x05 ? EOp::Add : (I.Opcode == 0x2D ? EOp::Sub : EOp::Xor), static_cast<uint64_t>(I.Imm));
			return true;
		}

		if (I.Map == 0 && I.Opcode == 0x8D && I.Mod != 3 && !I.bRipRelative && !I.bHasIndex && W >= 4)
		{
			const uint8_t Src = I.BaseFull;

			if (S.Regs[Src].bActive)
			{
				const uint8_t Dst = I.RegFull;
				Copy(S, Dst, Src, W, Out);
				Push(S.Regs[Dst], EOp::Add, static_cast<uint64_t>(static_cast<int64_t>(I.Disp)));
				S.Consts[Dst].bValid = false;
				return true;
			}

			return false;
		}

		if (I.bVex && I.Map == 3 && I.Opcode == 0xF0 && I.Mod == 3)
		{
			const uint8_t Src = I.RmFull;

			if (S.Regs[Src].bActive)
			{
				const uint8_t Dst = I.RegFull;
				const uint8_t Width = I.bW ? 8 : 4;
				Copy(S, Dst, Src, Width, Out);
				Push(S.Regs[Dst], EOp::Ror, static_cast<uint64_t>(I.Imm) & 0xFF);
				return true;
			}

			return false;
		}

		return false;
	}

	static void Step(FState& S, const X64::FInsn& I, FOut& Out)
	{
		for (FTrack& T : S.Regs)
		{
			if (T.bActive && ++T.Age > MaxAge)
				Finish(T, Out);
		}

		if (I.Flow == X64::EFlow::Call || I.Flow == X64::EFlow::CallIndirect)
		{
			for (int r : { 0, 1, 2, 8, 9, 10, 11 })
			{
				Finish(S.Regs[r], Out);
				S.Consts[r].bValid = false;
			}

			return;
		}

		if (I.Flow == X64::EFlow::Jmp)
			return;

		if (I.Flow == X64::EFlow::JmpIndirect || I.Flow == X64::EFlow::Ret || I.Flow == X64::EFlow::Int3)
		{
			for (int r = 0; r < 16; r++)
			{
				Finish(S.Regs[r], Out);
				S.Consts[r].bValid = false;
			}

			return;
		}

		if (HandleTracked(S, I, Out))
			return;

		if (IsReadOnly(I))
			return;

		if (I.Map == 1 && I.Opcode >= 0x40 && I.Opcode <= 0x4F && I.bHasModRM)
		{
			Finish(S.Regs[I.RegFull], Out);
			S.Consts[I.RegFull].bValid = false;
			return;
		}

		const uint8_t W = OpWidth(I);

		if (I.Map == 0 && I.Opcode == 0x8B && I.Mod != 3 && W >= 4)
		{
			const uint8_t Dst = I.RegFull;

			for (int r = 0; r < 16; r++)
			{
				if (S.Regs[r].bActive && Mentions(I, static_cast<uint8_t>(r)))
					Finish(S.Regs[r], Out);
			}

			FTrack& T = S.Regs[Dst];
			T = {};
			T.bActive = true;
			T.Width = W;
			T.bRip = I.bRipRelative;
			T.Source = I.bRipRelative ? static_cast<int64_t>(I.Disp) : static_cast<int64_t>(I.Disp);
			S.Consts[Dst].bValid = false;
			return;
		}

		for (int r = 0; r < 16; r++)
		{
			if (Mentions(I, static_cast<uint8_t>(r)))
			{
				if (S.Regs[r].bActive)
					Finish(S.Regs[r], Out);

				S.Consts[r].bValid = false;
			}
		}

		if (I.Map == 0 && !I.bHasModRM && I.Opcode >= 0xB8 && I.Opcode <= 0xBF)
		{
			S.Consts[I.RmFull] = { true, I.bW ? static_cast<uint64_t>(I.Imm) : (static_cast<uint64_t>(I.Imm) & 0xFFFFFFFFull) };
		}
		else if (I.Map == 0 && I.Opcode == 0xC7 && I.Mod == 3 && I.Reg == 0)
		{
			S.Consts[I.RmFull] = { true, I.bW ? static_cast<uint64_t>(I.Imm) : (static_cast<uint64_t>(I.Imm) & 0xFFFFFFFFull) };
		}
	}

	static void WalkFunction(uintptr_t Begin, uintptr_t End, FState& S, FOut& Out)
	{
		for (uintptr_t P = Begin; P < End;)
		{
			X64::FInsn I;

			if (!X64::Decode(reinterpret_cast<const uint8_t*>(P), I))
				break;

			const uintptr_t Next = P + I.Length;

			Step(S, I, Out);

			if (I.bRipRelative && I.Map == 0 && I.Opcode == 0x8B && I.Mod == 0)
			{
				FTrack& T = S.Regs[I.RegFull];

				if (T.bActive && T.Age == 0)
					T.Source = static_cast<int64_t>(Next + I.Disp);
			}

			P = Next;
		}

		for (FTrack& T : S.Regs)
			Finish(T, Out);
	}

	static bool WalkGuarded(uintptr_t Begin, uintptr_t End, FState& S, FOut& Out)
	{
		__try
		{
			WalkFunction(Begin, End, S, Out);
			return true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return false;
		}
	}

	FImage CurrentModule()
	{
		return FromMapped(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
	}

	FImage FromMapped(uintptr_t MappedBase)
	{
		FImage Image;

		uint8_t* Base = reinterpret_cast<uint8_t*>(MappedBase);
		IMAGE_NT_HEADERS* Nt = reinterpret_cast<IMAGE_NT_HEADERS*>(Base + reinterpret_cast<IMAGE_DOS_HEADER*>(Base)->e_lfanew);
		IMAGE_SECTION_HEADER* Section = IMAGE_FIRST_SECTION(Nt);

		Image.Base = reinterpret_cast<uintptr_t>(Base);

		for (int i = 0; i < Nt->FileHeader.NumberOfSections; i++)
		{
			if (Section[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)
			{
				Image.TextStart = Image.Base + Section[i].VirtualAddress;
				Image.TextEnd = Image.TextStart + Section[i].Misc.VirtualSize;
				break;
			}
		}

		const IMAGE_DATA_DIRECTORY& Dir = Nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
		Image.Functions = reinterpret_cast<const uint32_t*>(Base + Dir.VirtualAddress);
		Image.NumFunctions = Dir.Size / 12;

		return Image;
	}

	static std::string KeyOf(const FRaw& R)
	{
		std::string Key(reinterpret_cast<const char*>(&R.Width), 1);
		Key.append(reinterpret_cast<const char*>(&R.bRip), 1);
		Key.append(reinterpret_cast<const char*>(&R.Source), sizeof(R.Source));

		for (const FOp& Op : R.Ops)
		{
			Key.append(reinterpret_cast<const char*>(&Op.Kind), 1);
			Key.append(reinterpret_cast<const char*>(&Op.Value), sizeof(Op.Value));
		}

		return Key;
	}

	std::vector<FChain> LiftAll(const FImage& Image)
	{
		std::unordered_map<std::string, size_t> Index;
		std::vector<FChain> Chains;

		static FOut Out;
		static FState S;

		for (size_t i = 0; i < Image.NumFunctions; i++)
		{
			const uint32_t* F = Image.Functions + i * Image.FunctionStride;
			const uintptr_t Begin = Image.Base + F[0];
			const uintptr_t End = Image.Base + F[1];

			if (!F[0] || End <= Begin || Begin < Image.TextStart || End > Image.TextEnd || End - Begin > 0x40000)
				continue;

			S = {};
			Out.Num = 0;

			WalkGuarded(Begin, End, S, Out);

			for (uint32_t j = 0; j < Out.Num; j++)
			{
				const FRaw& R = Out.Items[j];
				const std::string Key = KeyOf(R);

				auto It = Index.find(Key);

				if (It != Index.end())
				{
					Chains[It->second].Count++;
					continue;
				}

				FChain C;
				C.Width = R.Width;
				C.bRipRelative = R.bRip;
				C.Source = R.Source;
				C.Count = 1;

				for (int k = 0; k < MaxOps; k++)
					C.Cipher.Ops[k] = R.Ops[k];

				Index.emplace(Key, Chains.size());
				Chains.push_back(C);
			}
		}

		return Chains;
	}

	bool SameFunction(const FCipher& A, const FCipher& B, uint8_t Width)
	{
		uint64_t X = 0x9E3779B97F4A7C15ull;

		for (int i = 0; i < 24; i++)
		{
			X ^= X << 13;
			X ^= X >> 7;
			X ^= X << 17;

			if (Width == 8)
			{
				if (Apply<uint64_t>(A, X) != Apply<uint64_t>(B, X))
					return false;
			}
			else if (Apply<uint32_t>(A, static_cast<uint32_t>(X)) != Apply<uint32_t>(B, static_cast<uint32_t>(X)))
			{
				return false;
			}
		}

		return true;
	}
}
