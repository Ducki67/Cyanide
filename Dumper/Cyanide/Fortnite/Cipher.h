#pragma once

#include <cstdint>
#include <string>
#include <format>

namespace FortCrypto
{
	enum class EOp : uint8_t
	{
		None,
		Not,
		Neg,
		Xor,
		Add,
		Sub,
		Ror,
	};

	struct FOp
	{
		EOp Kind = EOp::None;
		uint64_t Value = 0x0;
	};

	struct FCipher
	{
		FOp Ops[4] = {};

		constexpr bool IsPlain() const { return Ops[0].Kind == EOp::None; }
	};

	constexpr FOp Not() { return { EOp::Not, 0x0 }; }
	constexpr FOp Neg() { return { EOp::Neg, 0x0 }; }
	constexpr FOp Xor(uint64_t Key) { return { EOp::Xor, Key }; }
	constexpr FOp Add(uint64_t Key) { return { EOp::Add, Key }; }
	constexpr FOp Sub(uint64_t Key) { return { EOp::Sub, Key }; }
	constexpr FOp Ror(uint64_t Count) { return { EOp::Ror, Count }; }

	constexpr FCipher Ops(FOp A = {}, FOp B = {}, FOp C = {}, FOp D = {})
	{
		return { { A, B, C, D } };
	}

	template<typename T>
	constexpr T Rotr(T Value, uint64_t Count)
	{
		constexpr uint64_t Bits = sizeof(T) * 8;
		Count &= Bits - 1;
		return Count ? static_cast<T>((Value >> Count) | (Value << (Bits - Count))) : Value;
	}

	template<typename T>
	constexpr T Apply(const FCipher& Cipher, T Value)
	{
		for (const FOp& Op : Cipher.Ops)
		{
			switch (Op.Kind)
			{
			case EOp::None: return Value;
			case EOp::Not: Value = static_cast<T>(~Value); break;
			case EOp::Neg: Value = static_cast<T>(T(0) - Value); break;
			case EOp::Xor: Value = static_cast<T>(Value ^ static_cast<T>(Op.Value)); break;
			case EOp::Add: Value = static_cast<T>(Value + static_cast<T>(Op.Value)); break;
			case EOp::Sub: Value = static_cast<T>(Value - static_cast<T>(Op.Value)); break;
			case EOp::Ror: Value = Rotr<T>(Value, Op.Value); break;
			}
		}

		return Value;
	}

	inline std::string ToCode(const FCipher& Cipher, int Bits)
	{
		const char* Type = Bits == 32 ? "uint32" : "uint64";
		std::string Out;

		for (const FOp& Op : Cipher.Ops)
		{
			const uint64_t Key = Bits == 32 ? (Op.Value & 0xFFFFFFFFull) : Op.Value;

			switch (Op.Kind)
			{
			case EOp::None: return Out;
			case EOp::Not: Out += "\t\tX = ~X;\n"; break;
			case EOp::Neg: Out += std::format("\t\tX = {}(0) - X;\n", Type); break;
			case EOp::Xor: Out += std::format("\t\tX ^= {}(0x{:X}ull);\n", Type, Key); break;
			case EOp::Add: Out += std::format("\t\tX += {}(0x{:X}ull);\n", Type, Key); break;
			case EOp::Sub: Out += std::format("\t\tX -= {}(0x{:X}ull);\n", Type, Key); break;
			case EOp::Ror:
			{
				const uint64_t Count = Op.Value & (Bits - 1);

				if (Count)
					Out += std::format("\t\tX = (X >> {}) | (X << {});\n", Count, Bits - Count);
				break;
			}
			}
		}

		return Out;
	}

	inline std::string ToString(const FCipher& Cipher)
	{
		if (Cipher.IsPlain())
			return "Ops()";

		std::string Out = "Ops(";

		for (const FOp& Op : Cipher.Ops)
		{
			if (Op.Kind == EOp::None)
				break;

			if (Out.back() != '(')
				Out += ", ";

			switch (Op.Kind)
			{
			case EOp::Not: Out += "Not()"; break;
			case EOp::Neg: Out += "Neg()"; break;
			case EOp::Xor: Out += std::format("Xor(0x{:X})", Op.Value); break;
			case EOp::Add: Out += std::format("Add(0x{:X})", Op.Value); break;
			case EOp::Sub: Out += std::format("Sub(0x{:X})", Op.Value); break;
			case EOp::Ror: Out += std::format("Ror({})", Op.Value); break;
			default: break;
			}
		}

		return Out + ")";
	}
}
