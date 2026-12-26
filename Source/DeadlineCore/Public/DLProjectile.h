#pragma once
#include "DLEnvironment.h"
#include "DLTargets.h"
#include <vector>

namespace dl
{
// Round-number values for a generic rifle bullet. They are typical textbook
// magnitudes, not data for any particular rifle or ammunition.
struct ProjectileSettings
{
	double LaunchSpeed = 800;  // m/s
	double Gravity = 9.81;     // m/s^2
	double Drag = 0.0009;      // 1/m; acceleration = -Drag * AirDensity * |v_air| * v_air
	double AirDensity = 1;
	double MaxTime = 5;        // s
	double Step = 1.0 / 480;   // s
};

struct TrajectoryPoint
{
	double Time = 0;  // since launch
	Vec3 Position;
	Vec3 Velocity;
};

struct ShotInput
{
	Vec3 Origin;
	Vec3 Direction{1, 0, 0};
	double WorldTime = 0;  // simulation clock at launch; drives wind and target motion
};

struct ShotResult
{
	std::vector<TrajectoryPoint> Path;
	bool ReachedFace = false;  // crossed the plane of the target
	bool Hit = false;          // crossed inside the face
	FacePoint Impact;          // relative to the target centre at the moment of crossing
	Vec3 ImpactPosition;
	double FlightTime = 0;
};

inline Vec3 Acceleration(const ProjectileSettings& P, const WindField& W, const Vec3& Pos, const Vec3& Vel, double WorldTime)
{
	const Vec3 Air = Vel - W.Sample(Pos, WorldTime);
	return Air * (-P.Drag * P.AirDensity * Air.Length()) + Vec3{0, 0, -P.Gravity};
}

// Classic fourth-order Runge-Kutta.
inline TrajectoryPoint Advance(const ProjectileSettings& P, const WindField& W, const TrajectoryPoint& S, double LaunchTime, double H)
{
	const double T = LaunchTime + S.Time;
	const Vec3 V1 = S.Velocity, A1 = Acceleration(P, W, S.Position, V1, T);
	const Vec3 V2 = S.Velocity + A1 * (H / 2), A2 = Acceleration(P, W, S.Position + V1 * (H / 2), V2, T + H / 2);
	const Vec3 V3 = S.Velocity + A2 * (H / 2), A3 = Acceleration(P, W, S.Position + V2 * (H / 2), V3, T + H / 2);
	const Vec3 V4 = S.Velocity + A3 * H, A4 = Acceleration(P, W, S.Position + V3 * H, V4, T + H);
	return {S.Time + H,
		S.Position + (V1 + V2 * 2 + V3 * 2 + V4) * (H / 6),
		S.Velocity + (A1 + A2 * 2 + A3 * 2 + A4) * (H / 6)};
}

// Flies the projectile until it crosses the target plane or MaxTime passes.
// PathStride thins the stored path; launch and end points are always kept.
inline ShotResult Simulate(const ProjectileSettings& P, const WindField& W, const TargetFace& F, const ShotInput& In, int PathStride = 4)
{
	ShotResult R;
	const double H = Clamp(P.Step, 1e-4, 0.05);
	const Vec3 N = F.Normal();
	const int Stride = std::max(1, PathStride);
	TrajectoryPoint S{0, In.Origin, In.Direction.Normalized() * P.LaunchSpeed};
	R.Path.push_back(S);
	double D0 = (S.Position - F.CenterAt(In.WorldTime)).Dot(N);
	for (int I = 1; S.Time < P.MaxTime; ++I)
	{
		const double Dt = std::min(H, P.MaxTime - S.Time);
		const TrajectoryPoint Next = Advance(P, W, S, In.WorldTime, Dt);
		const double D1 = (Next.Position - F.CenterAt(In.WorldTime + Next.Time)).Dot(N);
		if ((D0 < 0) != (D1 < 0))
		{
			const double A = D0 / (D0 - D1);
			TrajectoryPoint E{S.Time + Dt * A, S.Position + (Next.Position - S.Position) * A,
				S.Velocity + (Next.Velocity - S.Velocity) * A};
			const Vec3 Rel = E.Position - F.CenterAt(In.WorldTime + E.Time);
			R.Path.push_back(E);
			R.ReachedFace = true;
			R.Impact = {Rel.Dot(F.Right), Rel.Dot(F.Up)};
			R.ImpactPosition = E.Position;
			R.FlightTime = E.Time;
			R.Hit = FaceRadius(F, R.Impact) <= 1.0;
			return R;
		}
		S = Next;
		D0 = D1;
		if (I % Stride == 0) R.Path.push_back(S);
	}
	if (R.Path.back().Time < S.Time) R.Path.push_back(S);
	R.FlightTime = S.Time;
	R.ImpactPosition = S.Position;
	return R;
}

// "Arc Assist": the scope lifts the launch direction so that, in still air and
// against a still target, the bullet meets the sight line at the focused distance.
// Wind and target motion stay the player's problem. Returns false when out of reach.
inline bool ArcAssist(const ProjectileSettings& P, const Vec3& Origin, const Vec3& AimPoint, Vec3& OutDirection)
{
	const Vec3 D = AimPoint - Origin;
	const double Flat = std::sqrt(D.X * D.X + D.Y * D.Y);
	OutDirection = D.Normalized();
	if (Flat < 1e-6) return false;
	const Vec3 Heading{D.X / Flat, D.Y / Flat, 0};
	WindField Still;
	Still.Settings = {0, 0, 0, 0, 1};
	TargetFace F;
	F.Anchor = AimPoint;
	F.Right = {-Heading.Y, Heading.X, 0};
	F.HalfSize = 1e6;
	auto Miss = [&](double Pitch, bool& Reached)
	{
		const ShotResult R = Simulate(P, Still, F, {Origin, {Heading.X * std::cos(Pitch), Heading.Y * std::cos(Pitch), std::sin(Pitch)}, 0}, 1 << 20);
		Reached = R.ReachedFace;
		return R.ReachedFace ? R.Impact.Up : -1e9;
	};
	const double Sight = std::atan2(D.Z, Flat);
	double Lo = Sight, Hi = std::min(Sight + 0.7, 1.4);
	bool Ok = false;
	if (Miss(Hi, Ok) < 0) return false;
	for (int I = 0; I < 40; ++I)
	{
		const double Mid = (Lo + Hi) / 2;
		(Miss(Mid, Ok) < 0 ? Lo : Hi) = Mid;
	}
	OutDirection = {Heading.X * std::cos(Hi), Heading.Y * std::cos(Hi), std::sin(Hi)};
	return true;
}
}
