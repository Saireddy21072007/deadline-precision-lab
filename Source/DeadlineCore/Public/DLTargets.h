#pragma once
#include "DLMath.h"

namespace dl
{
enum class MotionKind : std::uint8_t { Stationary, Shuttle, Sway, StopAndGo, Count };

// Motion is a pure function of time, so replay and prediction never drift from play.
struct TargetMotion
{
	MotionKind Kind = MotionKind::Stationary;
	Vec3 Axis{0, 1, 0};
	double Amplitude = 0;  // m either side of the anchor
	double Speed = 0;      // m/s; peak speed for Sway
	double Pause = 1;      // s at each end, StopAndGo only

	Vec3 Offset(double Time) const
	{
		if (Kind == MotionKind::Stationary || Amplitude <= 0 || Speed <= 0) return {};
		const Vec3 Dir = Axis.Normalized();
		if (Kind == MotionKind::Sway) return Dir * (Amplitude * std::sin(Time * Speed / Amplitude));

		const double Leg = 2 * Amplitude / Speed;
		const double Rest = Kind == MotionKind::StopAndGo ? std::max(0.0, Pause) : 0.0;
		const double Cycle = 2 * (Leg + Rest);
		double T = std::fmod(Time, Cycle);
		if (T < 0) T += Cycle;
		double S;
		if (T < Leg) S = -Amplitude + Speed * T;
		else if (T < Leg + Rest) S = Amplitude;
		else if (T < 2 * Leg + Rest) S = Amplitude - Speed * (T - Leg - Rest);
		else S = -Amplitude;
		return Dir * S;
	}
};

enum class TargetShape : std::uint8_t { Circle, Square };

// A flat face. Right and Up are orthonormal and lie in the face.
struct TargetFace
{
	Vec3 Anchor;
	Vec3 Right{0, 1, 0};
	Vec3 Up{0, 0, 1};
	double HalfSize = 0.5;
	TargetShape Shape = TargetShape::Circle;
	TargetMotion Motion;

	Vec3 CenterAt(double Time) const { return Anchor + Motion.Offset(Time); }
	Vec3 Normal() const
	{
		return Vec3{Right.Y * Up.Z - Right.Z * Up.Y, Right.Z * Up.X - Right.X * Up.Z,
			Right.X * Up.Y - Right.Y * Up.X}.Normalized();
	}
};

struct FacePoint
{
	double Right = 0, Up = 0;
	double Distance() const { return std::sqrt(Right * Right + Up * Up); }
};

// 0 at the centre, 1 at the edge, above 1 outside.
inline double FaceRadius(const TargetFace& F, const FacePoint& P)
{
	const double D = F.Shape == TargetShape::Circle ? P.Distance()
		: std::max(std::fabs(P.Right), std::fabs(P.Up));
	return F.HalfSize > 0 ? D / F.HalfSize : 1e9;
}
}
