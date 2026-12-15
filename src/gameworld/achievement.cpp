#include "./achievement.h"
#include "./save.h"

#include "../resources/paths.h"
#include "../util.h"
#include "../../../ModEngine/src/package.h"

#include <filesystem>

extern std::vector<Achievement> achievements;

std::optional<Achievement> parseAchievement(std::string filepath) {
  auto fileInfo = decomposePath(filepath);
  auto fileContent = readFileOrPackage(filepath);
  rapidjson::Document doc;
  rapidjson::ParseResult ok = doc.Parse(fileContent.c_str());

  if (!ok || !doc.IsObject()) {
    std::cout << "error parsing achievement file: " << filepath
              << " (" << fileContent << ")" << std::endl;
    return std::nullopt;
  }

  Achievement achievement{};

  {
    auto it = doc.FindMember("name");
    if (it != doc.MemberEnd() && it->value.IsString()) {
      achievement.name = it->value.GetString();
    }
  }

  {
    auto it = doc.FindMember("script");
    if (it != doc.MemberEnd() && it->value.IsString()) {
      achievement.script = fileInfo.dirPath + "/" + it->value.GetString();
    }
  }

  if (achievement.name.empty()) {
    std::cout << "achievement file missing name: " << filepath << std::endl;
    return std::nullopt;
  }

  if (!achievement.script.empty() && !fileExistsFromPackage(achievement.script)) {
    std::cout << "achievement script missing: " << achievement.script << std::endl;
    return std::nullopt;
  }

  return achievement;
}

std::vector<Achievement> loadAchievements() {
  std::vector<Achievement> loadedAchievements;
  auto achievementFiles = listFilesWithExtensionsFromPackage(paths::ACHIEVEMENT_CONFIG_DIRECTORY, {"json"});

  for (auto& achievementFile : achievementFiles) {
    const auto path = std::filesystem::path(achievementFile);
    if (path.filename() != "achievement.json" ||
        path.parent_path() == std::filesystem::path(paths::ACHIEVEMENT_CONFIG_DIRECTORY)) {
      continue;
    }
    auto achievement = parseAchievement(achievementFile);
    if (achievement.has_value()) {
      loadedAchievements.push_back(achievement.value());
    }
  }

  for (auto& achievement : loadedAchievements) {
    if (getSaveBoolValue("achievements", achievement.name, false)) {
      achievement.status = ACHIEVEMENT_UNLOCKED;
    }
  }

  return loadedAchievements;
}

std::optional<Achievement*> achievementByName(std::string name) {
  for (auto& achievement : achievements) {
    if (achievement.name == name) {
      return &achievement;
    }
  }
  return std::nullopt;
}

bool unlockAchievement(std::string name) {
  auto achievement = achievementByName(name);
  if (!achievement.has_value()) {
    return false;
  }
  if (achievement.value()->status == ACHIEVEMENT_UNLOCKED) {
    return true;
  }
  achievement.value()->status = ACHIEVEMENT_UNLOCKED;
  persistSave("achievements", name, true);
  std::cout << "achievement unlocked: " << name << std::endl;
  return true;
}

bool relockAchievement(std::string name) {
  auto achievement = achievementByName(name);
  if (!achievement.has_value()) {
    return false;
  }
  if (achievement.value()->status == ACHIEVEMENT_LOCKED) {
    return true;
  }
  achievement.value()->status = ACHIEVEMENT_LOCKED;
  persistSave("achievements", name, false);
  std::cout << "achievement relocked: " << name << std::endl;
  return true;
}

namespace achievement {
  void onQuestComplete(std::string quest){

  }
}