#include "./presence.h"

#include "../util.h"
#include "../../../ModEngine/src/steam.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>

std::vector<RichPresenceTemplate> richPresenceTemplates = {
  {"#Status", "Exploring %zone%"},
  {"#Combat", "Fighting in %zone%"},
  {"#Menu", "At the main menu"},
};

static std::vector<std::string> templateKeys(const std::string& text) {
  std::vector<std::string> keys;
  std::size_t searchStart = 0;
  while (true) {
    auto start = text.find('%', searchStart);
    if (start == std::string::npos) {
      return keys;
    }

    auto end = text.find('%', start + 1);
    if (end == std::string::npos) {
      return keys;
    }

    auto key = text.substr(start + 1, end - start - 1);
    if (!key.empty()) {
      bool alreadyAdded = false;
      for (auto& existingKey : keys) {
        if (existingKey == key) {
          alreadyAdded = true;
          break;
        }
      }
      if (!alreadyAdded) {
        keys.push_back(key);
      }
    }
    searchStart = end + 1;
  }
}

std::vector<RichPresenceTemplate> listRichPresenceTemplates() {
  auto configuredPresence = richPresenceTemplates;
  for (auto& presence : configuredPresence) {
    presence.keys = templateKeys(presence.english);
  }
  return configuredPresence;
}

bool setPresence(std::string token, std::vector<PresenceValue> values) {
  auto configuredPresence = listRichPresenceTemplates();
  modassert(!token.empty(), "rich presence token cannot be empty");
  if (token.empty()) {
    return false;
  }
  if (token.front() != '#') {
    token.insert(token.begin(), '#');
  }

  RichPresenceTemplate* selectedPresence = nullptr;
  for (auto& presence : configuredPresence) {
    if (presence.token == token) {
      selectedPresence = &presence;
      break;
    }
  }
  modassert(selectedPresence != nullptr, std::string("rich presence token is not configured: ") + token);
  if (selectedPresence == nullptr) {
    return false;
  }

  for (auto& value : values) {
    bool keyConfigured = false;
    for (auto& key : selectedPresence->keys) {
      if (key == value.key) {
        keyConfigured = true;
        break;
      }
    }
    modassert(keyConfigured, std::string("rich presence key is not configured for ") + token + ": " + value.key);
    if (!keyConfigured) {
      return false;
    }
  }

  for (auto& key : selectedPresence->keys) {
    bool valueProvided = false;
    for (auto& value : values) {
      if (value.key == key) {
        valueProvided = true;
        break;
      }
    }
    modassert(valueProvided, std::string("rich presence value missing for ") + token + ": " + key);
    if (!valueProvided) {
      return false;
    }
  }

  for (auto& value : values) {
    if (!modengine::steam::setRichPresence(
      modengine::steam::Presence{value.key, value.value}
    )) {
      return false;
    }
  }

  return modengine::steam::setRichPresence(
    modengine::steam::Presence{"steam_display", token}
  );
}

bool clearPresence() {
  return modengine::steam::setRichPresence(std::nullopt);
}

static std::string vdfValue(const std::string& value) {
  std::string escaped;
  for (char character : value) {
    if (character == '\\' || character == '"') {
      escaped += '\\';
    }
    escaped += character;
  }
  return "\"" + escaped + "\"";
}

bool exportSteamPresenceData(std::string outputDirectory) {
  std::error_code error;
  std::filesystem::create_directories(outputDirectory, error);
  if (error) {
    modassert(false, "could not create export directory");
  }

  std::ofstream localization(
    std::filesystem::path(outputDirectory) / "rich-presence.vdf"
  );
  if (!localization.is_open()) {
    std::cerr << "could not write rich presence export files in: " << outputDirectory << std::endl;
    return false;
  }

  localization << "\"lang\"\n{\n";
  localization << "    \"english\"\n    {\n";
  localization << "        \"tokens\"\n        {\n";

  auto exportedPresence = listRichPresenceTemplates();
  for (auto& presence : exportedPresence) {
    localization << "            " << vdfValue(presence.token) << "\t" << vdfValue(presence.english) << "\n";
  }

  localization << "        }\n";
  localization << "    }\n";
  localization << "}\n";

  std::cout << "exported " << exportedPresence.size()  << " Steam rich presence templates to " << outputDirectory << std::endl;
  return true;
}


namespace presence {
  bool SetMainMenu() {
    return ::setPresence("Menu", std::vector<PresenceValue>{});
  }

  bool SetStatus(std::string zone) {
    return ::setPresence("Status", std::vector<PresenceValue>{{"zone", zone}});
  }

  bool SetCombat(std::string zone) {
    return ::setPresence("Combat", std::vector<PresenceValue>{{"zone", zone}});
  }

  bool Clear() {
    return ::clearPresence();
  }
}
