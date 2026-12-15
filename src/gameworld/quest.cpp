#include "./quest.h"

#include "../resources/paths.h"
#include "../util.h"
#include "../../../ModEngine/src/package.h"

#include <filesystem>

extern std::vector<Quest> quests;
extern CustomApiBindings* gameapi;

std::optional<Quest> parseQuest(std::string filepath) {
  auto fileInfo = decomposePath(filepath);
  auto fileContent = readFileOrPackage(filepath);
  rapidjson::Document doc;
  rapidjson::ParseResult ok = doc.Parse(fileContent.c_str());

  if (!ok || !doc.IsObject()) {
    std::cout << "error parsing quest file: " << filepath  << " (" << fileContent << ")" << std::endl;
    return std::nullopt;
  }

  Quest quest{};

  {
    auto it = doc.FindMember("name");
    if (it != doc.MemberEnd() && it->value.IsString()) {
      quest.name = it->value.GetString();
    }
  }

  {
    auto it = doc.FindMember("script");
    if (it != doc.MemberEnd() && it->value.IsString()) {
      quest.script = fileInfo.dirPath + "/" + it->value.GetString();
    }
  }

  if (quest.name.empty()) {
    std::cout << "quest file missing name: " << filepath << std::endl;
    return std::nullopt;
  }

  if (!quest.script.empty() && !fileExistsFromPackage(quest.script)) {
    std::cout << "quest script missing: " << quest.script << std::endl;
    return std::nullopt;
  }

  return quest;
}

std::vector<Quest> loadQuests() {
  std::vector<Quest> loadedQuests;
  auto questFiles = listFilesWithExtensionsFromPackage(paths::QUEST_CONFIG_DIRECTORY, {"json"});

  for (auto& questFile : questFiles) {
    const auto path = std::filesystem::path(questFile);
    if (path.filename() != "quest.json" ||
        path.parent_path() == std::filesystem::path(paths::QUEST_CONFIG_DIRECTORY)) {
      continue;
    }
    auto quest = parseQuest(questFile);
    if (quest.has_value()) {
      loadedQuests.push_back(quest.value());
    }
  }

  return loadedQuests;
}

void addQuest(Quest quest) {
  modassert(!questByName(quest.name).has_value(), "cannot add duplicate quest: " + quest.name);
  quests.push_back(quest);
}

std::optional<Quest*> questByName(std::string name) {
  for (auto& quest : quests) {
    if (quest.name == name) {
      return &quest;
    }
  }
  return std::nullopt;
}

bool startQuest(std::string name) {
  auto questFilepath =
      std::string(paths::QUEST_CONFIG_DIRECTORY) + "/" + name + "/quest.json";
  auto definition = parseQuest(questFilepath);
  if (!definition.has_value()) {
    return false;
  }

  auto quest = questByName(definition.value().name);
  if (!quest.has_value() || quest.value()->status != QUEST_INACTIVE) {
    return false;
  }

  if (quest.value()->script.empty()) {
    return setQuestStatus(definition.value().name, QUEST_ACTIVE);
  }

  if (!fileExistsFromPackage(quest.value()->script)) {
    std::cerr << "quest script missing: " << quest.value()->script << std::endl;
    return false;
  }

  try {
    auto binary = gameapi->compileToBinary(readFileOrPackage(quest.value()->script));
    if (!binary.has_value()) {
      std::cerr << "failed to compile quest script: " << quest.value()->script << std::endl;
      return false;
    }
    gameapi->startVmFromBinary(std::move(binary.value()));
  } catch (const std::exception& error) {
    std::cerr << "failed to start quest script " << quest.value()->script << ": " << error.what() << std::endl;
    return false;
  }

  return setQuestStatus(definition.value().name, QUEST_ACTIVE);
}

bool setQuestStatus(std::string name, QuestStatus status) {
  auto quest = questByName(name);
  if (!quest.has_value()) {
    return false;
  }
  quest.value()->status = status;
  if (status == QUEST_COMPLETED){
    achievement::onQuestComplete(name);
  }
  return true;
}
