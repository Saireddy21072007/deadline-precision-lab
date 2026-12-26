#pragma once
#include "DLMath.h"
#include <vector>

namespace dl
{
// A place that bends the general wind, such as a ridge gap or a sheltered hollow.
struct WindZone
{
	Vec3 Center;
	double Radius = 50;
	double SpeedScale = 1;
	double TurnDegrees = 0;
};

struct WindSettings
{
	double Speed = 4;            // m/s
	double HeadingDegrees = 90;  // direction the air moves TOWARD; 0 = +X, 90 = +Y
	double GustFraction = 0.25;  // share of Speed that slow gusts add or remove
	double Turbulence = 0.1;     // share of Speed that fast, local eddies add
	std::uint32_t Seed = 1;
};

// Wind is a pure function of position and time. Replays, foliage, flags, audio and
// the projectile all sample the same field, so what the player sees is what acts.
class WindField
{
public:
	WindSettings Settings;
	std::vector<WindZone> Zones;

	Vec3 Sample(const Vec3& P, double Time) const
	{
		double Speed = Settings.Speed;
		double Heading = Settings.HeadingDegrees;
		for (const WindZone& Z : Zones)
		{
			const Vec3 D = P - Z.Center;
			const double Dist = std::sqrt(D.X * D.X + D.Y * D.Y);
			if (Z.Radius <= 0 || Dist >= Z.Radius) continue;
			const double W = SmoothStep(1.0 - Dist / Z.Radius);
			Speed *= Lerp(1.0, Z.SpeedScale, W);
			Heading += Z.TurnDegrees * W;
		}
		const std::uint32_t S = Settings.Seed;
		const double Gust = Noise1(Time * 0.22 + P.X * 0.004, S) * Settings.GustFraction;
		Heading += Noise1(Time * 0.13, S + 1) * 18.0 * Settings.GustFraction;
		const double Eddy = Speed * Settings.Turbulence;
		const double Rad = Heading * Pi / 180.0;
		const double Flow = std::max(0.0, Speed * (1.0 + Gust));
		return {
			std::cos(Rad) * Flow + Eddy * Noise1(Time * 1.7 + P.X * 0.05, S + 2),
			std::sin(Rad) * Flow + Eddy * Noise1(Time * 1.9 + P.Y * 0.05, S + 3),
			Eddy * 0.4 * Noise1(Time * 1.5 + P.X * 0.03, S + 4)};
	}
};

enum class WeatherKind : std::uint8_t { Clear, Cloudy, Fog, LightRain, HeavyRain, Count };

struct WeatherState
{
	double CloudCover = 0.15;   // 0..1
	double FogDensity = 0.05;   // 0..1
	double Rain = 0;            // 0..1
	double Visibility = 2000;   // m
	double AirDensity = 1;      // multiplies drag
	double WindScale = 1;       // multiplies WindSettings::Speed
	double GustScale = 1;
};

inline WeatherState WeatherPreset(WeatherKind K)
{
	switch (K)
	{
	case WeatherKind::Cloudy:    return {0.70, 0.12, 0.00, 1400, 1.02, 1.2, 1.2};
	case WeatherKind::Fog:       return {0.55, 0.85, 0.00, 220, 1.05, 0.4, 0.6};
	case WeatherKind::LightRain: return {0.85, 0.30, 0.35, 800, 1.06, 1.3, 1.3};
	case WeatherKind::HeavyRain: return {1.00, 0.50, 1.00, 380, 1.12, 1.8, 1.7};
	default:                     return {};
	}
}

inline WeatherState BlendWeather(const WeatherState& A, const WeatherState& B, double T)
{
	const double S = SmoothStep(T);
	return {Lerp(A.CloudCover, B.CloudCover, S), Lerp(A.FogDensity, B.FogDensity, S), Lerp(A.Rain, B.Rain, S),
		Lerp(A.Visibility, B.Visibility, S), Lerp(A.AirDensity, B.AirDensity, S),
		Lerp(A.WindScale, B.WindScale, S), Lerp(A.GustScale, B.GustScale, S)};
}
}
