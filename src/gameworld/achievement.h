#ifndef MOD_AFTERWORLD_ACHIEVEMENT
#define MOD_AFTERWORLD_ACHIEVEMENT

#include <optional>
#include <string>
#include <vector>

enum AchievementStatus {
  ACHIEVEMENT_LOCKED,
  ACHIEVEMENT_UNLOCKED,
};

struct Achievement {
  std::string name;
  std::string displayName;
  std::string description;
  std::string script;
  AchievementStatus status = ACHIEVEMENT_LOCKED;
};

std::vector<Achievement> loadAchievements(bool);
bool exportSteamAchievementData(std::string outputDirectory);
bool unlockAchievement(std::string name);
bool relockAchievement(std::string name);

namespace achievement {
  void onQuestComplete(std::string quest);
};

#endif
