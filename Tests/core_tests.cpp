// Engine-free tests for DeadlineCore. Run with Scripts/Validation/run_core_tests.py.
#include "DLAcademy.h"
#include "DLProgress.h"
#include <chrono>
#include <cstdio>
#include <string>
using namespace dl;

static int Failures = 0, Checks = 0;
#define CHECK(C) do { ++Checks; if (!(C)) { ++Failures; std::printf("FAIL line %d: %s\n", __LINE__, #C); } } while (0)
#define NEAR(A, B, T) do { ++Checks; const double a_ = (A), b_ = (B); if (!(std::fabs(a_ - b_) <= (T))) { ++Failures; std::printf("FAIL line %d: %s = %.9g, expected %.9g\n", __LINE__, #A, a_, b_); } } while (0)

static WindField Calm() { WindField W; W.Settings = {0, 0, 0, 0, 1}; return W; }
static WindField Side(double S) { WindField W; W.Settings = {S, 90, 0, 0, 1}; return W; }
static TargetFace FaceAt(double X, double Z = 0, double Half = 1) { TargetFace F; F.Anchor = {X, 0, Z}; F.HalfSize = Half; return F; }

static void Projectile()
{
	ProjectileSettings P; P.Drag = 0;
	// Vacuum flight has a closed form.
	ShotResult R = Simulate(P, Calm(), FaceAt(400), {{}, {1, 0, 0}, 0});
	CHECK(R.ReachedFace);
	NEAR(R.FlightTime, 0.5, 1e-9);
	NEAR(R.Impact.Up, -0.5 * 9.81 * 0.25, 1e-3);
	// Straight-line drag has a closed form: v = v0 / (1 + k v0 t).
	P.Drag = 0.0009; P.Gravity = 0;
	R = Simulate(P, Calm(), FaceAt(300), {{}, {1, 0, 0}, 0});
	NEAR(R.Path.back().Velocity.X, 800 * std::exp(-0.0009 * 300), 2e-2);
	NEAR(R.FlightTime, (std::exp(0.0009 * 300) - 1) / (0.0009 * 800), 1e-5);
	// Step size must not matter.
	P.Gravity = 9.81;
	ProjectileSettings Fine = P; Fine.Step = P.Step / 4;
	const ShotResult A = Simulate(P, Side(8), FaceAt(400), {{}, {1, 0, 0}, 0}), B = Simulate(Fine, Side(8), FaceAt(400), {{}, {1, 0, 0}, 0});
	NEAR(A.Impact.Right, B.Impact.Right, 1e-3);
	NEAR(A.Impact.Up, B.Impact.Up, 1e-3);
	CHECK(A.Impact.Right > 0.3);
	WindField Back = Side(8); Back.Settings.HeadingDegrees = 270;
	const ShotResult L = Simulate(P, Back, FaceAt(400), {{}, {1, 0, 0}, 0});
	NEAR(L.Impact.Right, -A.Impact.Right, 1e-9);
	// With no drag, wind has nothing to push on.
	P.Drag = 0;
	NEAR(Simulate(P, Side(20), FaceAt(300), {{}, {1, 0, 0}, 0}).Impact.Right, 0, 1e-12);
	// Never arrives: finishes at MaxTime, stores the end point.
	R = Simulate(P, Calm(), FaceAt(300), {{}, {-1, 0, 0}, 0});
	CHECK(!R.ReachedFace && !R.Hit);
	NEAR(R.Path.back().Time, P.MaxTime, 1e-9);
}

static void Assist()
{
	ProjectileSettings P;
	for (double X : {50.0, 300.0, 700.0})
		for (double Z : {-30.0, 0.0, 40.0})
		{
			Vec3 Dir;
			CHECK(ArcAssist(P, {0, 0, 2}, {X, 25, Z}, Dir));
			TargetFace F = FaceAt(X, Z); F.Anchor.Y = 25;
			const ShotResult R = Simulate(P, Calm(), F, {{0, 0, 2}, Dir, 0});
			CHECK(R.Hit);
			NEAR(R.Impact.Distance(), 0, 0.02);
		}
	Vec3 Dir;
	CHECK(!ArcAssist(P, {}, {9000, 0, 0}, Dir));
	CHECK(!ArcAssist(P, {}, {}, Dir));
}

static void Environment()
{
	WindField W; W.Settings = {6, 90, 0.4, 0.2, 9};
	const Vec3 A = W.Sample({10, 20, 0}, 33.25), B = W.Sample({10, 20, 0}, 33.25);
	CHECK(A.X == B.X && A.Y == B.Y && A.Z == B.Z);
	double Lo = 1e9, Hi = 0, Jump = 0, Prev = W.Sample({}, 0).Length();
	for (int I = 1; I < 6000; ++I)
	{
		const double S = W.Sample({}, I / 60.0).Length();
		Lo = std::min(Lo, S); Hi = std::max(Hi, S); Jump = std::max(Jump, std::fabs(S - Prev)); Prev = S;
	}
	CHECK(Lo > 1 && Hi < 11 && Hi - Lo > 1);
	CHECK(Jump < 0.25);  // no visible snaps at 60 Hz
	WindField Z = Side(5); Z.Zones.push_back({{100, 0, 0}, 40, 2, 0});
	NEAR(Z.Sample({100, 0, 0}, 0).Length(), 10, 1e-9);
	NEAR(Z.Sample({141, 0, 0}, 0).Length(), 5, 1e-9);
	NEAR(LerpDegrees(350, 10, 0.5), 360, 1e-9);
	const WeatherState C = WeatherPreset(WeatherKind::Clear), H = WeatherPreset(WeatherKind::HeavyRain);
	NEAR(BlendWeather(C, H, 0).Rain, C.Rain, 0); NEAR(BlendWeather(C, H, 1).Rain, H.Rain, 1e-12);
	NEAR(BlendWeather(C, H, 0.5).Visibility, (C.Visibility + H.Visibility) / 2, 1e-9);
}

static void Targets()
{
	for (MotionKind K : {MotionKind::Shuttle, MotionKind::Sway, MotionKind::StopAndGo})
	{
		TargetMotion M{K, {0, 2, 0}, 4, 3, 0.5};
		double Max = 0, Prev = M.Offset(0).Y, Step = 0;
		for (int I = 1; I < 5000; ++I)
		{
			const double Y = M.Offset(I * 0.01).Y;
			Max = std::max(Max, std::fabs(Y)); Step = std::max(Step, std::fabs(Y - Prev)); Prev = Y;
		}
		NEAR(Max, 4, 0.05);
		CHECK(Step <= 3 * 0.01 + 1e-9);
	}
	CHECK(TargetMotion{}.Offset(7).Length() == 0);
	TargetFace F = FaceAt(1); F.Shape = TargetShape::Square;
	CHECK(FaceRadius(F, {0.9, 0.9}) < 1);
	F.Shape = TargetShape::Circle;
	CHECK(FaceRadius(F, {0.9, 0.9}) > 1);
}

static void Review()
{
	ProjectileSettings P;
	TargetFace F = FaceAt(300, 0, 1.5);
	Vec3 Dir; ArcAssist(P, {}, F.Anchor, Dir);
	const ShotInput In{{}, Dir, 5};
	ShotResult R = Simulate(P, Calm(), F, In);
	ShotScore S = ScoreShot(F, R, true, {0, 0});
	CHECK(S.Accuracy >= 99 && S.Ring == 5 && S.Prediction >= 98);
	CHECK(ReviewShot(P, Calm(), F, In, R, F.Anchor, true, {}).Explanation.find("matched") != std::string::npos);

	const WindField W = Side(9);
	R = Simulate(P, W, F, In);
	ShotReview V = ReviewShot(P, W, F, In, R, F.Anchor, true, {0, 0});
	double Wind = 0; for (auto& C : V.Causes) if (C.What == Cause::Wind) Wind = C.Shift.Right;
	NEAR(Wind, R.Impact.Right, 0.02);
	CHECK(V.Explanation.find("to the right") != std::string::npos);
	S = ScoreShot(F, R, true, R.Impact);
	CHECK(S.Prediction == 100);

	F.Motion = {MotionKind::Shuttle, {0, 1, 0}, 10, 3, 0};
	R = Simulate(P, Calm(), F, {{}, Dir, 0.5});
	V = ReviewShot(P, Calm(), F, {{}, Dir, 0.5}, R, F.CenterAt(0.5), false, {});
	double Move = 0; for (auto& C : V.Causes) if (C.What == Cause::TargetMotion) Move = C.Shift.Right;
	NEAR(Move, -3 * R.FlightTime, 0.05);

	R = Simulate(P, Calm(), FaceAt(300), {{}, {-1, 0, 0}, 0});
	S = ScoreShot(F, R, true, {});
	CHECK(S.Accuracy == 0 && S.Prediction == 0);
	CHECK(!ReviewShot(P, Calm(), F, In, R, {}, false, {}).Headline.empty());
}

static void Academy()
{
	CHECK(Lessons().size() == 6);
	for (const Lesson& L : Lessons())
	{
		const Experiment& X = L.Lab;
		for (int I = 0; I <= 10; ++I)
		{
			const double V = Lerp(X.Min, X.Max, I / 10.0), O = X.Evaluate(V);
			CHECK(std::isfinite(O));
			CHECK(PredictionPasses(X, V, O));
			for (int J = 0; J <= 8; ++J) { const GraphPoint G = X.Curve(V, J / 8.0); CHECK(std::isfinite(G.X) && std::isfinite(G.Y)); }
		}
		CHECK(!PredictionPasses(X, X.Start, X.Evaluate(X.Start) * 2));
	}
	// The claims made in the explanations.
	NEAR(lab::ArcRange(30), lab::ArcRange(60), 1e-6);
	CHECK(lab::ArcRange(45) > lab::ArcRange(44) && lab::ArcRange(45) > lab::ArcRange(46));
	NEAR(lab::FallTime(48) / lab::FallTime(12), 2, 1e-12);
	CHECK(lab::DragSpeed(0.04) > lab::DragSpeed(0.02) / 2);
	CHECK(lab::WindDrift(12) < 12 * 3 && lab::WindDrift(12) > 0);
	NEAR(lab::ViewAngle(1), 60, 1e-9);
}

static void Progression()
{
	Progress P;
	CHECK(P.Level() == 1);
	P.Xp = 199; CHECK(P.Level() == 1);
	P.Xp = 200; CHECK(P.Level() == 2);
	P.Xp = 600; CHECK(P.Level() == 3);
	P = {};
	ShotFacts F; F.Hit = true; F.Score.Accuracy = 96;
	CHECK(P.RecordShot(F).size() == 2);
	CHECK(P.RecordShot(F).empty());
	F = {}; F.Predicted = true; F.Score.Prediction = 85;
	const auto New = P.RecordShot(F);
	CHECK(New.size() == 1 && New[0] == "honest_miss");
	NEAR(P.MeanPrediction(), 85, 0);
	NEAR(P.MeanAccuracy(), 64, 0);
	P.CompleteChallenge("c", 300, true); P.CompleteChallenge("c", 200, false);
	CHECK(P.PersonalBest["c"] == 300);
	const int Before = P.Xp;
	P.CompleteModule("wind", 6); const int Once = P.Xp; P.CompleteModule("wind", 6);
	CHECK(Once > Before && P.Xp == Once);
	for (const Lesson& L : Lessons()) P.CompleteModule(L.Id, Lessons().size());
	CHECK(P.Earned.count("scholar") == 1);
}

static void Speed()
{
	ProjectileSettings P; WindField W; W.Settings = {6, 90, 0.4, 0.2, 9};
	const TargetFace F = FaceAt(600);
	const auto T0 = std::chrono::steady_clock::now();
	double Sum = 0;
	for (int I = 0; I < 200; ++I) Sum += Simulate(P, W, F, {{}, {1, 0, 0.05}, I * 0.1}).Impact.Right;
	const double Us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - T0).count() / 200;
	std::printf("one 600 m shot: %.0f us (checksum %.3f)\n", Us, Sum);
	CHECK(Us < 5000);
}

int main()
{
	Projectile(); Assist(); Environment(); Targets(); Review(); Academy(); Progression(); Speed();
	std::printf("%d checks, %d failures\n", Checks, Failures);
	return Failures ? 1 : 0;
}
