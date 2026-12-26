// Units are metres and seconds throughout.
// Axes match Unreal: X forward, Y right, Z up.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dl
{
constexpr double Pi = 3.14159265358979323846;

struct Vec3
{
	double X = 0, Y = 0, Z = 0;
	Vec3 operator+(const Vec3& O) const { return {X + O.X, Y + O.Y, Z + O.Z}; }
	Vec3 operator-(const Vec3& O) const { return {X - O.X, Y - O.Y, Z - O.Z}; }
	Vec3 operator*(double S) const { return {X * S, Y * S, Z * S}; }
	double Dot(const Vec3& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
	double Length() const { return std::sqrt(Dot(*this)); }
	Vec3 Normalized() const
	{
		const double L = Length();
		return L > 1e-12 ? *this * (1.0 / L) : Vec3{};
	}
};

inline double Clamp(double V, double Lo, double Hi) { return std::max(Lo, std::min(Hi, V)); }
inline double Lerp(double A, double B, double T) { return A + (B - A) * T; }
inline double SmoothStep(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }

// Shortest-arc interpolation, so a wind shift from 350 to 10 degrees does not sweep the long way.
inline double LerpDegrees(double A, double B, double T)
{
	return A + std::remainder(B - A, 360.0) * T;
}

inline double HashUnit(std::int64_t N, std::uint32_t Seed)
{
	std::uint64_t H = static_cast<std::uint64_t>(N) * 0x9E3779B97F4A7C15ull + Seed * 0xBF58476D1CE4E5B9ull;
	H ^= H >> 30; H *= 0xBF58476D1CE4E5B9ull;
	H ^= H >> 27; H *= 0x94D049BB133111EBull;
	H ^= H >> 31;
	return static_cast<double>(H >> 11) / 9007199254740992.0;
}

// Smooth deterministic noise in [-1, 1].
inline double Noise1(double T, std::uint32_t Seed)
{
	const double F = std::floor(T);
	const auto I = static_cast<std::int64_t>(F);
	return Lerp(HashUnit(I, Seed), HashUnit(I + 1, Seed), SmoothStep(T - F)) * 2.0 - 1.0;
}
}
