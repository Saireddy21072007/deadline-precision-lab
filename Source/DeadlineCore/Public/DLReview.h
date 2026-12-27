#pragma once
#include "DLProjectile.h"
#include <string>
#include <vector>

namespace dl
{
struct ShotScore
{
	int Accuracy = 0;    // 0..100, how near the centre
	int Prediction = 0;  // 0..100, how near the player's marker
	int Ring = 0;        // 5 centre .. 1 edge, 0 miss
	double PredictionError = 0;  // m
};

// Prediction is judged against a tolerance that widens with target size, so an
// honest miss that was called correctly still earns credit.
inline ShotScore ScoreShot(const TargetFace& F, const ShotResult& R, bool HasPrediction, const FacePoint& Predicted)
{
	ShotScore S;
	if (!R.ReachedFace) return S;
	const double Rad = FaceRadius(F, R.Impact);
	if (R.Hit)
	{
		S.Accuracy = static_cast<int>(std::lround(100 - 60 * Rad));
		S.Ring = std::max(1, 5 - static_cast<int>(Rad * 5));
	}
	if (HasPrediction)
	{
		S.PredictionError = FacePoint{R.Impact.Right - Predicted.Right, R.Impact.Up - Predicted.Up}.Distance();
		const double Tolerance = std::max(0.5, F.HalfSize * 2);
		S.Prediction = static_cast<int>(std::lround(100 * std::exp(-S.PredictionError / Tolerance)));
	}
	return S;
}

enum class Cause : std::uint8_t { Aim, Wind, Drag, TargetMotion };

struct Contribution
{
	Cause What = Cause::Aim;
	FacePoint Shift;  // how far this cause moved the impact on the face
};

struct ShotReview
{
	std::vector<Contribution> Causes;  // largest shift first
	std::string Headline;
	std::string Explanation;
};

// Finds what each influence did by re-flying the same launch with one influence
// removed. These are "what if it had been absent" differences; influences interact,
// so they need not add up exactly to the miss.
inline ShotReview ReviewShot(const ProjectileSettings& P, const WindField& W, const TargetFace& F, const ShotInput& In,
	const ShotResult& Actual, const Vec3& AimPoint, bool HasPrediction, const FacePoint& Predicted)
{
	ShotReview Out;
	if (!Actual.ReachedFace)
	{
		Out.Headline = "The bullet never reached the target.";
		Out.Explanation = "Gravity and air resistance ended the flight before the target's distance. Aim higher, or turn Arc Assist on.";
		return Out;
	}
	auto Shift = [&](Cause C, const ShotResult& Without)
	{
		if (Without.ReachedFace)
			Out.Causes.push_back({C, {Actual.Impact.Right - Without.Impact.Right, Actual.Impact.Up - Without.Impact.Up}});
	};
	const Vec3 AimRel = AimPoint - F.CenterAt(In.WorldTime);
	Out.Causes.push_back({Cause::Aim, {AimRel.Dot(F.Right), AimRel.Dot(F.Up)}});
	{
		WindField Calm;
		Calm.Settings = {0, 0, 0, 0, 1};
		Shift(Cause::Wind, Simulate(P, Calm, F, In, 1 << 20));
	}
	{
		// Wind acts through drag, so removing drag here in still air avoids counting wind twice.
		WindField Calm;
		Calm.Settings = {0, 0, 0, 0, 1};
		ProjectileSettings Slick = P;
		Slick.Drag = 0;
		const ShotResult WithDrag = Simulate(P, Calm, F, In, 1 << 20), NoDrag = Simulate(Slick, Calm, F, In, 1 << 20);
		if (WithDrag.ReachedFace && NoDrag.ReachedFace)
			Out.Causes.push_back({Cause::Drag, {WithDrag.Impact.Right - NoDrag.Impact.Right, WithDrag.Impact.Up - NoDrag.Impact.Up}});
	}
	if (F.Motion.Kind != MotionKind::Stationary)
	{
		TargetFace Frozen = F;
		Frozen.Anchor = F.CenterAt(In.WorldTime);
		Frozen.Motion = {};
		Shift(Cause::TargetMotion, Simulate(P, W, Frozen, In, 1 << 20));
	}
	std::stable_sort(Out.Causes.begin(), Out.Causes.end(),
		[](const Contribution& A, const Contribution& B) { return A.Shift.Distance() > B.Shift.Distance(); });

	auto Num = [](double V) { const long T = std::lround(std::fabs(V) * 10); return std::to_string(T / 10) + "." + std::to_string(T % 10); };
	auto Length = [&Num](double V) { return std::fabs(V) < 1 ? std::to_string(std::lround(std::fabs(V) * 100)) + " cm" : Num(V) + " metres"; };
	auto Side = [](double V) { return V >= 0 ? "right" : "left"; };

	Out.Headline = Actual.Hit ? "Hit, " + Length(Actual.Impact.Distance()) + " from the centre."
		: "Missed the centre by " + Length(Actual.Impact.Distance()) + ".";
	std::string& E = Out.Explanation;
	if (HasPrediction)
	{
		const double Err = FacePoint{Actual.Impact.Right - Predicted.Right, Actual.Impact.Up - Predicted.Up}.Distance();
		E = Err < 0.3 ? "Your prediction matched the result. " : "Your prediction was " + Length(Err) + " from the result. ";
	}
	for (const Contribution& C : Out.Causes)
	{
		if (C.Shift.Distance() < 0.05) continue;
		const double R = C.Shift.Right;
		switch (C.What)
		{
		case Cause::Aim:
			E += "You aimed " + Length(C.Shift.Distance()) + " from the target's centre. ";
			break;
		case Cause::Wind:
			if (std::fabs(R) >= 0.05)
				E += "Moving air pushed the bullet " + Num(R) + " metres to the " + Side(R) + ". ";
			else
				E += "Wind along the flight line changed the height by " + Num(C.Shift.Up) + " metres. ";
			break;
		case Cause::Drag:
			E += "Air resistance slowed the bullet, so gravity had longer to act and it arrived " + Num(C.Shift.Up) + " metres "
				+ (C.Shift.Up < 0 ? "lower" : "higher") + " than it would in empty space. ";
			break;
		case Cause::TargetMotion:
			// The impact is measured from the moving centre, so the target went the other way.
			E += "The target moved " + Num(C.Shift.Distance()) + " metres during the " + Num(Actual.FlightTime) + " second flight. ";
			break;
		}
	}
	if (!E.empty()) E.pop_back();
	return Out;
}
}
