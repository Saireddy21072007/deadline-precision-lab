#pragma once
#include "DLProjectile.h"
#include <array>
#include <functional>
#include <string>
#include <vector>

namespace dl
{
struct GraphPoint { double X = 0, Y = 0; };

// One variable the learner changes, one quantity they predict.
struct Experiment
{
	const char* Variable;
	const char* VariableUnit;
	double Min, Max, Start;
	const char* Outcome;
	const char* OutcomeUnit;
	double (*Evaluate)(double Value);          // the quantity to predict
	GraphPoint (*Curve)(double Value, double U);  // graph of the run, U in 0..1
	const char* GraphX;
	const char* GraphY;
};

struct Lesson
{
	const char* Id;
	const char* Title;
	std::array<const char*, 3> Ideas;
	const char* Task;
	Experiment Lab;
	const char* Explanation;
};

namespace lab
{
// Neutral lab objects: a ball in a test chamber, a cart on a track, a glass lens.
constexpr double Gravity = 9.81;

inline TrajectoryPoint DropBall(double Speed, double PitchDeg, double Drag, double Wind, double Time)
{
	ProjectileSettings P;
	P.LaunchSpeed = Speed; P.Gravity = Gravity; P.Drag = Drag;
	WindField W;
	W.Settings = {Wind, 90, 0, 0, 1};
	const double A = PitchDeg * Pi / 180;
	TrajectoryPoint S{0, {}, Vec3{std::cos(A), 0, std::sin(A)} * Speed};
	const int N = std::max(1, static_cast<int>(std::ceil(Time * 120)));
	for (int I = 0; I < N; ++I) S = Advance(P, W, S, 0, Time / N);
	return S;
}

inline double FlightTime(double Pitch) { return 2 * 30 * std::sin(Pitch * Pi / 180) / Gravity; }
inline double ArcRange(double Pitch) { return DropBall(30, Pitch, 0, 0, FlightTime(Pitch)).Position.X; }
inline GraphPoint ArcCurve(double Pitch, double U)
{
	const Vec3 P = DropBall(30, Pitch, 0, 0, FlightTime(Pitch) * U).Position;
	return {P.X, P.Z};
}
inline double WindDrift(double Wind) { return DropBall(30, 0, 0.02, Wind, 3).Position.Y; }
inline GraphPoint WindCurve(double Wind, double U) { return {3 * U, DropBall(30, 0, 0.02, Wind, 3 * U).Position.Y}; }

// A signal crosses 60 m at 40 m/s while a cart rolls past. How far ahead must it be sent?
inline double CartLead(double Speed) { return Speed * 60.0 / 40.0; }
inline GraphPoint CartCurve(double Speed, double U) { return {1.5 * U, Speed * 1.5 * U}; }

inline double DragSpeed(double Drag) { return DropBall(30, 0, Drag, 0, 2).Velocity.X; }
inline GraphPoint DragCurve(double Drag, double U) { return {2 * U, DropBall(30, 0, Drag, 0, 2 * U).Velocity.X}; }

// Field of view through an ideal magnifier with a 60 degree eye view.
inline double ViewAngle(double Zoom) { return 2 * std::atan(std::tan(30 * Pi / 180) / std::max(1.0, Zoom)) * 180 / Pi; }
inline GraphPoint ViewCurve(double Zoom, double U) { const double Z = Lerp(1, std::max(1.0, Zoom), U); return {Z, ViewAngle(Z)}; }

// Free lab: which drop height gives which fall time?
inline double FallTime(double Height) { return std::sqrt(2 * Height / Gravity); }
inline GraphPoint FallCurve(double Height, double U) { const double T = FallTime(Height) * U; return {T, Height - 0.5 * Gravity * T * T}; }
}

inline const std::vector<Lesson>& Lessons()
{
	static const std::vector<Lesson> All = {
		{"projectile", "Projectile motion",
			{"Position says where something is. Velocity says how position changes.",
			 "Acceleration says how velocity changes. Gravity accelerates everything downward at a steady rate.",
			 "Sideways motion carries on while the fall speeds up. Together they draw a curve."},
			"A ball is thrown at 30 m/s with no air in the chamber. Pick a launch angle and predict how far it lands.",
			{"Launch angle", "deg", 5, 85, 30, "Landing distance", "m", lab::ArcRange, lab::ArcCurve, "Distance (m)", "Height (m)"},
			"A steeper throw stays up longer but crosses the ground more slowly. In a chamber without air the two effects balance at 45 degrees, and pairs such as 30 and 60 degrees land in the same place."},
		{"wind", "Moving air",
			{"Wind is air with a velocity: it has a speed and a direction.",
			 "An object feels the air's motion relative to itself, not relative to the ground.",
			 "The sideways push needs time to act, so longer flights drift more."},
			"A light ball crosses the chamber for 3 seconds while a side wind blows. Choose the wind speed and predict the drift.",
			{"Side wind", "m/s", 0, 12, 4, "Sideways drift", "m", lab::WindDrift, lab::WindCurve, "Time (s)", "Drift (m)"},
			"The drift curve starts flat and steepens because wind first has to build up sideways speed. The ball never drifts faster than the air that pushes it."},
		{"prediction", "Motion and prediction",
			{"At constant velocity, distance equals speed multiplied by time.",
			 "Acceleration means the speed itself is changing, so that simple rule needs updating.",
			 "Relative motion is what one moving thing sees of another."},
			"A signal needs 1.5 seconds to reach a track. A cart rolls along it at constant speed. Predict how far the cart moves before the signal arrives.",
			{"Cart speed", "m/s", 0, 10, 3, "Distance moved", "m", lab::CartLead, lab::CartCurve, "Time (s)", "Position (m)"},
			"The position graph is a straight line and its slope is the speed. To meet a moving object you look ahead by its speed multiplied by the travel time."},
		{"drag", "Air resistance",
			{"Moving through air means pushing air aside, and the air pushes back.",
			 "In this model the resistance grows with the square of the speed through the air.",
			 "Drag always points against the motion relative to the air."},
			"A ball starts at 30 m/s. Choose the drag setting and predict its forward speed after 2 seconds.",
			{"Drag setting", "1/m", 0, 0.06, 0.01, "Forward speed", "m/s", lab::DragSpeed, lab::DragCurve, "Time (s)", "Speed (m/s)"},
			"Speed falls quickly at first and then more gently, because a slower ball meets less resistance. Doubling the drag setting does not halve the final speed."},
		{"optics", "Optical systems",
			{"A magnifying lens system spreads a small part of the scene across your view.",
			 "Field of view is the angle of the scene you can see at once.",
			 "Magnification also enlarges shake, haze and blur. It cannot restore detail the air has hidden."},
			"Your eye sees 60 degrees with no magnification. Pick a magnification and predict the field of view.",
			{"Magnification", "x", 1, 12, 4, "Field of view", "deg", lab::ViewAngle, lab::ViewCurve, "Magnification (x)", "Field of view (deg)"},
			"Field of view shrinks quickly at first, then slowly. More magnification shows finer detail in a smaller window, so finding a target becomes harder."},
		{"experiment", "Scientific experiments",
			{"Change one variable and hold the others still.",
			 "Write the prediction down before you look at the result.",
			 "A wrong prediction is useful: it shows which part of your idea needs work."},
			"A ball is released at rest in the airless chamber. Pick the height and predict how long it takes to land.",
			{"Release height", "m", 1, 60, 12, "Fall time", "s", lab::FallTime, lab::FallCurve, "Time (s)", "Height (m)"},
			"Four times the height takes only twice as long, because the ball is moving faster near the end. Try 12 and then 48 to check."}};
	return All;
}

// A prediction passes when it lands within 15% of the result, or within 2% of the
// outcome's full range when the result is near zero.
inline bool PredictionPasses(const Experiment& X, double Value, double Predicted)
{
	const double Actual = X.Evaluate(Value);
	double Top = 0;
	for (int I = 0; I <= 20; ++I) Top = std::max(Top, std::fabs(X.Evaluate(Lerp(X.Min, X.Max, I / 20.0))));
	return std::fabs(Predicted - Actual) <= std::max(0.15 * std::fabs(Actual), 0.02 * Top);
}
}
