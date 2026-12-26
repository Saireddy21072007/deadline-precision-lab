#pragma once
#include "DLReview.h"
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace dl
{
struct AchievementInfo { const char* Id; const char* Title; const char* Description; };

inline const std::vector<AchievementInfo>& Achievements()
{
	static const std::vector<AchievementInfo> All = {
		{"first_ring", "First ring", "Hit any target."},
		{"dead_centre", "Dead centre", "Score 95 or more for accuracy."},
		{"called_it", "Called it", "Score 90 or more for prediction."},
		{"honest_miss", "Honest miss", "Miss the target but predict the miss to 80 or better."},
		{"wind_reader", "Wind reader", "Hit a target while wind moved the bullet at least half a metre."},
		{"moving_mark", "Moving mark", "Hit a moving target."},
		{"first_lesson", "Curious", "Complete a physics module."},
		{"scholar", "Scholar", "Complete every physics module."},
		{"challenge_clear", "Challenge clear", "Complete a challenge."}};
	return All;
}

struct ShotFacts
{
	ShotScore Score;
	bool Hit = false;
	bool Predicted = false;
	bool TargetMoving = false;
	double WindShift = 0;
};

// Plain player record. The game layer saves and loads these fields.
struct Progress
{
	int Xp = 0;
	int Shots = 0;
	int Hits = 0;
	double AccuracySum = 0;
	int Predictions = 0;
	double PredictionSum = 0;
	std::map<std::string, int> PersonalBest;  // challenge id -> score
	std::set<std::string> Modules;
	std::set<std::string> Earned;

	// Level n starts at 100 * n * (n - 1) XP, counting from level 1.
	int Level() const { return static_cast<int>((1 + std::sqrt(1 + Xp / 25.0)) / 2); }
	double MeanAccuracy() const { return Shots ? AccuracySum / Shots : 0; }
	double MeanPrediction() const { return Predictions ? PredictionSum / Predictions : 0; }

	// Each returns the ids of achievements earned by this call.
	std::vector<std::string> RecordShot(const ShotFacts& F)
	{
		++Shots;
		Hits += F.Hit;
		AccuracySum += F.Score.Accuracy;
		if (F.Predicted) { ++Predictions; PredictionSum += F.Score.Prediction; }
		Xp += F.Score.Accuracy / 10 + (F.Predicted ? F.Score.Prediction / 5 : 0);
		std::vector<std::string> New;
		if (F.Hit) Earn("first_ring", New);
		if (F.Score.Accuracy >= 95) Earn("dead_centre", New);
		if (F.Predicted && F.Score.Prediction >= 90) Earn("called_it", New);
		if (F.Predicted && !F.Hit && F.Score.Prediction >= 80) Earn("honest_miss", New);
		if (F.Hit && F.WindShift >= 0.5) Earn("wind_reader", New);
		if (F.Hit && F.TargetMoving) Earn("moving_mark", New);
		return New;
	}

	std::vector<std::string> CompleteModule(const std::string& Id, std::size_t ModuleCount)
	{
		std::vector<std::string> New;
		if (Modules.insert(Id).second) Xp += 75;
		Earn("first_lesson", New);
		if (Modules.size() >= ModuleCount) Earn("scholar", New);
		return New;
	}

	std::vector<std::string> CompleteChallenge(const std::string& Id, int Score, bool Passed)
	{
		std::vector<std::string> New;
		auto It = PersonalBest.find(Id);
		if (It == PersonalBest.end()) PersonalBest[Id] = Score;
		else It->second = std::max(It->second, Score);
		if (Passed) { Xp += 50; Earn("challenge_clear", New); }
		return New;
	}

private:
	void Earn(const char* Id, std::vector<std::string>& New)
	{
		if (Earned.insert(Id).second) { Xp += 25; New.push_back(Id); }
	}
};
}
