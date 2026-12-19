#include "./achievement.h"
#include "./save.h"

#include "../resources/paths.h"
#include "../util.h"
#include "../../../ModEngine/src/package.h"
#include "../../../ModEngine/src/steam.h"

#include <filesystem>
#include <fstream>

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

  achievement.displayName = achievement.name;
  {
    auto it = doc.FindMember("display_name");
    if (it != doc.MemberEnd() && it->value.IsString()) {
      achievement.displayName = it->value.GetString();
    }
  }

  {
    auto it = doc.FindMember("description");
    if (it != doc.MemberEnd() && it->value.IsString()) {
      achievement.description = it->value.GetString();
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

std::vector<Achievement> loadAchievements(bool loadStatus) {
  std::vector<Achievement> loadedAchievements;
  auto achievementFiles = listFilesWithExtensionsFromPackage(paths::ACHIEVEMENT_CONFIG_DIRECTORY, {"json"});

  for (auto& achievementFile : achievementFiles) {
    const auto path = std::filesystem::path(achievementFile);
    if (path.parent_path() == std::filesystem::path(paths::ACHIEVEMENT_CONFIG_DIRECTORY)) {
      continue;
    }
    auto achievement = parseAchievement(achievementFile);
    if (achievement.has_value()) {
      loadedAchievements.push_back(achievement.value());
    }
  }

  if (loadStatus){
    for (auto& achievement : loadedAchievements) {
      if (getSaveBoolValue("achievements", achievement.name, false)) {
        achievement.status = ACHIEVEMENT_UNLOCKED;
      }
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


  modengine::steam::unlockAchievement(name);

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
  modengine::steam::lockAchievement(name);

  return true;
}

namespace achievement {
  void onQuestComplete(std::string quest){

  }
}

// ====================
bool exportSteamAchievementData(std::string outputDirectory) {
  auto csvValue = [](const std::string& value) {
    if (value.find_first_of(",\"\r\n") == std::string::npos) {
      return value;
    }

    std::string escaped;
    for (char character : value) {
      escaped += character;
      if (character == '"') {
        escaped += '"';
      }
    }
    return "\"" + escaped + "\"";
  };

  std::error_code error;
  std::filesystem::create_directories(outputDirectory, error);
  if (error) {
    modassert(false, "could not create export directory");
  }

  auto exportedAchievements = achievements;

  std::ofstream definitions(std::filesystem::path(outputDirectory) / "achievements-definitions.csv");
  std::ofstream localization(std::filesystem::path(outputDirectory) / "achievements-localization.csv");
  if (!definitions.is_open() || !localization.is_open()) {
    std::cerr << "could not write achievement export files in: " << outputDirectory << std::endl;
    return false;
  }

  definitions << "api_name,setid,permission,spoiler,archived,progress_stat_name,progress_stat_min,progress_stat_max\n";
  localization << "api_name,field,english\n";

  for (auto& achievement : exportedAchievements) {
    definitions  << csvValue(achievement.name) << ",,"  << "Client,false,false,,,\n";
    localization << csvValue(achievement.name) << ",name," << csvValue(achievement.displayName) << "\n" << csvValue(achievement.name) << ",description," << csvValue(achievement.description) << "\n";
  }

  std::cout << "exported " << exportedAchievements.size()   << " Steam achievements to " << outputDirectory << std::endl;
  return true;
}
