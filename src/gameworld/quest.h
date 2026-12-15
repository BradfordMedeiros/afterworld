#ifndef MOD_AFTERWORLD_QUEST
#define MOD_AFTERWORLD_QUEST

#include <optional>
#include <string>
#include <vector>
#include "./achievement.h"

enum QuestStatus {
  QUEST_INACTIVE,
  QUEST_ACTIVE,
  QUEST_COMPLETED,
  QUEST_FAILED,
};

struct Quest {
  std::string name;
  std::string script;
  QuestStatus status = QUEST_INACTIVE;
};

std::optional<Quest> parseQuest(std::string filepath);
std::vector<Quest> loadQuests();
void addQuest(Quest quest);
std::optional<Quest*> questByName(std::string name);
bool startQuest(std::string filepath);
bool setQuestStatus(std::string name, QuestStatus status);

#endif
