#ifndef MOD_AFTERWORLD_PRESENCE
#define MOD_AFTERWORLD_PRESENCE

#include <string>
#include <vector>

struct RichPresenceTemplate {
  std::string token;
  std::string english;
  std::vector<std::string> keys;
};

struct PresenceValue {
  std::string key;
  std::string value;
};

std::vector<RichPresenceTemplate> listRichPresenceTemplates();
bool exportSteamPresenceData(std::string outputDirectory);
bool setPresence(std::string token, std::vector<PresenceValue> values);
bool clearPresence();

namespace presence {
  bool SetMainMenu();
  bool SetStatus(std::string zone);
  bool SetCombat(std::string zone);
  bool Clear();
}

#endif
