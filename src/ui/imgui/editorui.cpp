#include "./editorui.h"
#include "../../resources/paths.h"
#include "../../gamecontrol/gametypes.h"
#include "./copilot/copilot_console.h"

extern CustomApiBindings* gameapi;
extern GameTypes gametypeSystem;

void startMode(bool loadedScene);
void stopMode(bool unloadedScene);

void resetLevel();
void updateArcadeObj(objid id, std::string newType);
void rebootMachine(objid id);
void popHistory();

std::optional<std::string> ScenegraphView(std::string directory, FILE_EXTENSION_TYPE type);

objid makeArcadeObj(objid sceneId){
    std::string name = std::string("arcade-") + uniqueNameSuffix();

    std::unordered_map<std::string, GameobjAttributes> submodelAttributes;
    GameobjAttributes attr { .attr = {
      { "mesh", paths::MODEL_ARCADE },
      { "tint", glm::vec4(1.f, 1.f, 1.f, 1.f) },
      { "texture", "../ModEngine/res/textures/hexglow.png" },
      { "arcade-cabinet", "true" },
    }};

    GameobjAttributes screenAttr { .attr = {
      { "arcade", "invaders" },
    }};

    submodelAttributes[name + "/screen"] = screenAttr;

    return gameapi -> makeObjectAttr(
      sceneId, 
      name, 
      attr, 
      submodelAttributes
    ).value();
}


void renderArcade(bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId){
  if (includePanel){
    ImGui::Begin("Arcade");
  }

  ImGui::Text("Arcade");

  if (ImGui::Button("Create")){
    makeArcadeObj(sceneId.value());
  }


  if (objectToDetail.has_value()){
    auto arcade = getSingleAttr(objectToDetail.value(), "arcade-cabinet");
    bool isArcade = arcade.has_value();

    if (isArcade){
      bool isPlayable = false;
      ImGui::Checkbox("Playable", &isPlayable);

      std::vector<std::string> games {
        "none",
        "tennis",
        "invaders",
        "helicopter",
        "rhythm",
        "interact",
      };
      static int selectedGame = 0;
      if (ImGui::BeginCombo("Game", games.at(selectedGame).c_str())){
          for (int i = 0; i < games.size(); i++){
              bool selected = (selectedGame == i);
              if (ImGui::Selectable(games.at(i).c_str(), selected)){
                 selectedGame = i;
              }
              if (selected){
                ImGui::SetItemDefaultFocus();
              }
          }
          ImGui::EndCombo();
      }    

      if (ImGui::Button("Update Arcade")){
        auto screenObj = findChildObjBySuffix(objectToDetail.value(), "screen");
        updateArcadeObj(screenObj.value(), games.at(selectedGame));
      }


    }else{
      ImGui::Text("Not an arcade obj");
    }
  }

  auto selectedFile = ScenegraphView("../gameresources/textures/", IMAGE_EXTENSION);
  if (selectedFile.has_value()){
    std::cout << "selected file: " << selectedFile.value() << std::endl;
    setGameObjectTexture(objectToDetail.value(), selectedFile.value());
  }

  if (includePanel){
    ImGui::End();
  }     
}



UiSettings uiSettings{};
UiSettings* getUiSettings(){
  return &uiSettings;
}

// pos 0.5 is center, 1.f is right, 0.f is left
// pos 0.5 is center, 1.f is up, 0.f is down
// alignment -> 0,5 is center, 1.f is right, 0.f is left
//            ->0.5 is center, 1.f is up, 0.f is down

void renderBackground(const char* name, glm::vec4 tint = glm::vec4(1.f, 1.f, 1.f, 1.f), float widthPercent = 1.f, float heightPercent = 1.f, std::optional<std::string> texture = std::optional<std::string>(std::nullopt)){
    ImGuiViewport* viewport = ImGui::GetMainViewport();

    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(ImVec2(viewport->Size.x * widthPercent, viewport->Size.y * heightPercent));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0., 0.f, 0.f, 0.f));

    ImGui::Begin(name, nullptr, flags);

    {
      std::string defaultTextureName = texture.has_value() ? texture.value() : "./res/textures/testgradient.png";
      auto textureId = gameapi->getTextureSamplerId(defaultTextureName).value();

      // Center image horizontally and vertically
      //ImGui::SetCursorPos(ImVec2(cursor.x, cursor.y + (available.y - imageHeight) * 0.333));

      ImGui::GetWindowDrawList()->AddImage(
          (ImTextureID)(intptr_t)textureId,
          viewport->Pos,
          ImVec2(
              viewport->Pos.x + viewport->Size.x,
              viewport->Pos.y + viewport->Size.y
          ),
          ImVec2(0, 1),
          ImVec2(1, 0),
          IM_COL32(255 * tint.x, 255 * tint.y, 255 * tint.z, 255 * tint.w)
      );
    }

    ImGui::PopStyleColor();
    
    ImGui::End();

}


void renderMoreUi(){
  std::vector<std::string> windowOrdering {};

  updateLLMConsole();
  drawFade();

  // Temporarily hide the FPS HUD while working in the engine editor.
  if (uiSettings.showFpsHud && gametypeSystem.name == "fps" && false){
    auto widget = widgetByNameSymbol(getSymbol("Hud"));
    if (widget.has_value()){
      renderLayoutCenter("fps-hud-layout", *widget.value());
    }
  }

  if (uiSettings.showGameSettings){
    auto view = viewByName(getSymbol("GameSettings"));
    // drawTools.drawRect(0.f, 0.f, 2.f, 2.f, false, glm::vec4(0.2f, 0.2f, 0.2f, opacity), true, std::nullopt, "../gameresources/build/textures/evilpattern.png", std::nullopt, std::nullopt);
    renderBackground("game-settings-background", glm::vec4(0.3f, 0.3f, 0.3f, 0.6f), 1.f, 1.f,  paths::TEXTURE_EVILPATTERN);
    windowOrdering.push_back("game-settings-background");
    windowOrdering.push_back("game-settings");
    windowOrdering.push_back("game-settings-select" );
    renderLayout(*view.value());    
  }
  
  if (uiSettings.ballModeUi){
      {
        if (uiSettings.ballModeUi -> ballMode.levelComplete.has_value() || uiSettings.ballModeUi -> ballMode.showComplete){
          renderBackground("##levelcomplete-background", glm::vec4(1.f, 1.f, 1.f, 0.6f));
        }

        {
          auto& widget = *widgetByNameSymbol(getSymbol("game-ball-progress")).value();
          renderLayoutAlignUpCenterHorz("main-menu2-ball-progress-layout", widget, ImVec2(1.f, 0.5f), ImVec2(0.f, 1.f), ImVec2(700.f, 500.f));
          windowOrdering.push_back("main-menu2-ball-progress-layout");
        }

        if (uiSettings.ballModeUi -> ballMode.showRhythmUi){

          auto uiMoveOffset = getActiveControllable(getDefaultPlayerIndex()).value() -> uiMoveOffset;
          auto uiOffset = glm::vec2(uiMoveOffset.x,  -uiMoveOffset.y);

          auto& widget = *widgetByNameSymbol(getSymbol("game-ball-rhythm")).value();
          renderLayoutAlignUpCenterHorz("rhythm-ui-layout", widget, ImVec2(0.5f, 0.5f), ImVec2(0.f, 0.5f), ImVec2(1000.f + 50 * uiOffset.x, 1000.f + 50 * uiOffset.y));
          windowOrdering.push_back("rhythm-ui-layout");
        }

      }
  }

  if (uiSettings.showTerminal){
    auto& widget = *widgetByNameSymbol(getSymbol("terminal")).value();
    renderLayoutCenter("terminal-layout", widget);
    windowOrdering.push_back("terminal-layout");
  }
  
  if (uiSettings.showMainMenu){
    auto& widget = *widgetByNameSymbol(getSymbol("main-menu")).value();
    renderLayoutAlignUpCenterHorz("main-menu-layout", widget, ImVec2(0.5f, 0.5f), ImVec2(0.5f, 0.5f), ImVec2(700.f, 500.f));
    windowOrdering.push_back("main-menu-layout");
  }

  if (uiSettings.showPauseMenu){
    renderBackground("##pausemenu-background");
    auto& widget = *widgetByNameSymbol(getSymbol("pause-menu")).value();
    renderLayoutAlignUpCenterHorz("pause-menu-layout", widget, ImVec2(0.5f, 0.5f), ImVec2(0.5f, 0.5f), ImVec2(300.f, 100.f));
    windowOrdering.push_back("pause-menu-layout");
  }

  if (uiSettings.showDeadMenu){
    renderBackground("##deadmenu-background");
    auto& widget = *widgetByNameSymbol(getSymbol("dead-menu")).value();
    renderLayoutAlignUpCenterHorz("dead-menu-layout", widget, ImVec2(0.5f, 0.5f), ImVec2(0.5f, 0.5f), ImVec2(300.f, 100.f));
    windowOrdering.push_back("dead-menu-layout");
  }

  if (uiSettings.showLevelSelect){
    renderBackground("level-select-background", glm::vec4(0.3f, 0.3f, 0.3f, 0.6f), 1.f, 1.f,  paths::TEXTURE_EVILPATTERN);

    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(screen);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

    ImGui::Begin("level-select-layout", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove  | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);

    auto& widgetList = *widgetByNameSymbol(getSymbol("level-list")).value();
    auto& widgetDetail = *widgetByNameSymbol(getSymbol("level-detail")).value();

    renderLayoutHalf(widgetList, widgetDetail);

    ImGui::End();
    windowOrdering.push_back("level-select-layout");

    ImGui::PopStyleVar(2);
  }

  bool showNavigation = uiSettings.showLevelSelect || uiSettings.showGameSettings;
  if (uiSettings.liveMenu.has_value()){
      if(uiSettings.liveMenu.value().liveMenu -> options.showSettings){
        auto view = viewByName(getSymbol("GameSettings"));
        // drawTools.drawRect(0.f, 0.f, 2.f, 2.f, false, glm::vec4(0.2f, 0.2f, 0.2f, opacity), true, std::nullopt, "../gameresources/build/textures/evilpattern.png", std::nullopt, std::nullopt);
        //renderBackground("game-settings-background", glm::vec4(0.3f, 0.3f, 0.3f, 0.6f), 1.f, 1.f,  "../gameresources/build/textures/evilpattern.png");
        windowOrdering.push_back("game-settings-background");
        windowOrdering.push_back("game-settings");
        windowOrdering.push_back("game-settings-select" );
        renderSplitLayout(*view.value(), glm::vec2(0.f, 100.f));     
        showNavigation = true;     
      }else if (uiSettings.liveMenu.value().liveMenu -> options.showStageSelect){
        //renderBackground("stage-select-background", glm::vec4(0.3f, 0.3f, 0.3f, 0.6f), 1.f, 1.f,  "../gameresources/build/textures/evilpattern.png");

        ImVec2 screen = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(screen);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

        auto size = ImVec2(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y * 0.8f);
        auto& widget = *widgetByNameSymbol(getSymbol("stage-select")).value();
        renderLayoutAlignUpCenterHorz("stage-select-layout", widget, ImVec2(0.5f, 0.5f), ImVec2(0.5f, 0.5f), size);

        //windowOrdering.push_back("stage-select-layout");

        ImGui::PopStyleVar(2);


        showNavigation = true;     
      }else{
        auto& widget = *widgetByNameSymbol(getSymbol("main-menu2")).value();
        renderLayoutAlignUpCenterHorz("main-menu2-livemenu-layout", widget, ImVec2(0.5f, 0.5f), ImVec2(0.5f, 0.5f), ImVec2(700.f, 500.f));    
      }
  }



  if (showNavigation){
    auto& widget = *widgetByNameSymbol(getSymbol("navigation")).value();

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.f, 0.f, 1.f, 0.f));

    renderLayoutAlignUpCenterHorz("nav-layout", widget, ImVec2(0.f, 0.f), ImVec2(1.f, 0.5f), ImVec2(100.f, 200.f));
    windowOrdering.push_back("nav-layout");

    ImGui::PopStyleColor();
  }

  {
    auto textDisplayUi = getSimpleTextDisplayUi();
    if (textDisplayUi.has_value()){
      auto& widget = *widgetByNameSymbol(getSymbol("ball-text-display")).value();
      renderLayoutAlignUpCenterHorz("ball-text-display-view", widget, ImVec2(0.5f, 0.5f), ImVec2(0.5f, 0.5f), ImGui::GetIO().DisplaySize);
      //windowOrdering.push_back("ball-text-display-view");      
    }

  }

  static std::optional<float> showConsoleTime;
  if (uiSettings.showConsole){
    if (!showConsoleTime.has_value()){
      showConsoleTime = gameapi -> timeSeconds(true);
    }
    float elapsedTime = gameapi -> timeSeconds(true) - showConsoleTime.value();

    auto& widget = *widgetByNameSymbol(getSymbol("console")).value();

    float sizeRatio = 0.75f;
    float percentage = glm::min(1.f, elapsedTime / 0.25f);
    //renderBackground("##console-background", percentage, 1.f, sizeRatio);
    {
      //renderLayoutCenter("console-layout", widget);
      auto size = ImVec2(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y * sizeRatio);
      auto color = getImGuiColor(getSymbol("console-color"), glm::vec4(0.f, 0.f, 0.f, 0.f));
      renderLayoutAlignUpCenterHorz("console-layout", widget, ImVec2(1.f, 1.f), ImVec2(0.f, 1.f - percentage), size, color);
      windowOrdering.push_back("console-layout");
    }
      
  }else{
    showConsoleTime = std::nullopt;
  }


  for (auto& window : windowOrdering){
    ImGuiWindow* navWindow = ImGui::FindWindowByName(window.c_str());
    ImGui::BringWindowToDisplayFront(navWindow);
  }

}


void initImGuiGameUi(){
    getImGuiColor(getSymbol("main-color"), glm::vec4(0.f, 1.f, 0.f, 1.f));
    getImGuiColor(getSymbol("secondary-color"), glm::vec4(1.f, 0.f, 0.f, 1.f));


    // Systems
    { 
      registerWidget("level", "system", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderLevelPanel(includePanel);
      });   
      registerWidget("Trigger", "system", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderTriggerPanel(includePanel);
      });   
      registerWidget("animations", "system", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderAnimations(includePanel);
      });  
      registerWidget("debug-gametype", "system", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderGameType(includePanel);
      });  
      registerWidget("debug-hitpoints", "system", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderHitpoints(includePanel);
      });  
      registerWidget("debug-inventory", "system", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderInventory(includePanel);
      });  
      registerWidget("Fur Shell", "widgets", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderFurShellPanel(includePanel);
      });
      registerWidget("Achievements", "system", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderAchievementsPanel(includePanel);
      });
      registerWidget("Rich Presence", "system", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderRichPresencePanel(includePanel);
      });
    }

    // Fps
    { 
      std::optional<std::string> weaponsUi = std::nullopt;
      registerWidget("FPS - Weapons", weaponsUi, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderWeaponsPanel(includePanel);
      });       
      registerWidget("FPS - Traits", weaponsUi, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderTraitsPanel(includePanel);
      });
      registerWidget("Hud", weaponsUi, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderFpsHud(includePanel);
      });       
      registerWidget("Spawn", "fps", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderSpawnPanel(includePanel);
      });     
      registerWidget("Props", "fps", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderPropPanel(includePanel, sceneId);
      }); 
      registerWidget("arcade", "fps", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderArcade(includePanel, objectToDetail, sceneId);
      });
    }

    // Ball
    { 
      registerWidget("Game - Ball", "ball", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderBallGameplay(includePanel);
      });     
      registerWidget("game-ball-progress", std::nullopt, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          if (getUiSettings() -> ballModeUi){
            renderBallProgressInfo(includePanel, *getUiSettings() -> ballModeUi);
          }
      });     

      registerWidget("stage-select", "ball", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
         renderStageSelectPanel(includePanel);
      });   

      registerWidget("game-ball-rhythm", "ball", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
        renderRhythmPanel(includePanel);
      });

      registerWidget("ball-text-display", "ball", [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
        auto textDisplayUi = getSimpleTextDisplayUi();
        if (textDisplayUi.has_value()){
          renderSimpleTextDump(includePanel, *textDisplayUi.value());
        }else{
          renderSimpleTextDump(includePanel, SimpleTextDisplayUi{});
        }
      });

    }

    // Audio and mixing
    { 
      registerWidget("mixing", std::nullopt, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderMixingPanel(includePanel);
      });
      registerWidget("mixing-detail", std::nullopt, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderMixingDetailPanel(includePanel);
      });  
    }

    // in game ui
    { 
      //std::optional<std::string> menu = "in-game-ui";
      std::optional<std::string> menu;
      registerWidget("main-menu", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderMainMenu(includePanel);
      });
      registerWidget("main-menu2", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          if (getUiSettings() -> liveMenu.has_value()){
            renderMainMenu2(includePanel,  getUiSettings() -> liveMenu.value());
          }
      });
      registerWidget("pause-menu", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderPauseMenu(includePanel);
      });
      registerWidget("dead-menu", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderDeadMenu(includePanel);
      });
      registerWidget("terminal", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderTerminal(includePanel);
      });
      registerWidget("navigation", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderNavigation(includePanel, []() -> void {
            if (uiSettings.liveMenu.has_value()){
              uiSettings.liveMenu.value().liveMenu -> options.showSettings = false;
              uiSettings.liveMenu.value().liveMenu -> options.showStageSelect = false;
            }else{
              popHistory();
            } 
          });
      });  
      registerWidget("level-list", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderLevelList(includePanel);
      });  
      registerWidget("level-detail", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderLevelDetail(includePanel);
      });
      registerWidget("console", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
        renderConsole(includePanel);
      });  
      registerWidget("game-settings-select", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderGameSettingsControlPanel(includePanel);
      });
      registerWidget("game-settings", menu, [](bool includePanel, std::optional<objid> objectToDetail, std::optional<objid> sceneId) -> void {
          renderGameSettingsView(includePanel);
      });
    }


    registerAction("Start", "Mode", []() -> void {
      startMode(false);
    });
    registerAction("Stop", "Mode", []() -> void {
      stopMode(false);
      resetLevel();
    });

    registerView("Mixing", false,  { "mixing" }, { "mixing-detail" }, DIVIDED_LAYOUT);
    registerView("FPS", false, { "FPS - Weapons" }, { "FPS - Traits" }, DIVIDED_LAYOUT);
    registerView("GameSettings", true,{ "game-settings-select" }, { "game-settings" }, SPLIT_LAYOUT);

    setGuiFn(renderMoreUi);
}



/*
  DockConfiguration {
    .title = "Spawn",
    .configFields = {
      DockButtonConfig {
        .buttonText = "Create Spawnpoint",
        .onClick = []() -> void {
          std::string spawnpointFile("../afterworld/scenes/prefabs/gameplay/spawnpoint.rawscene");
          std::unordered_map<std::string, AttributeValue> attrs;
          attrs["+spawnpoint|spawn"] = std::string("|") + enemyTypes.at(0);
          dockConfigApi.createPrefab(spawnpointFile, attrs);
        },
      },
      DockOptionConfig {
        .options = enemyTypes,
        .onClick = [](std::string&, int index) -> void {
          dockConfigApi.setObjAttr("+spawnpoint|spawn", std::string("|") + enemyTypes.at(index));
        },
        .getSelectedIndex = [](void) -> int {
          auto attr = dockConfigApi.getObjAttr("+spawnpoint|spawn");
          if (!attr.has_value()){
            return -1;
          }
          auto spawnStr = std::get_if<std::string>(&attr.value());
          modassert(spawnStr, "invalid type for spawnStr");

          for (int i = 0; i < enemyTypes.size(); i++){
            if (enemyTypes.at(i) == spawnStr -> substr(1, spawnStr -> size())){
              return i;
            }
          }
          return -1;
        }
      },
      DockCheckboxConfig {
        .label = "Spawn On Load",
        .isChecked = []() -> bool {
          auto attr = dockConfigApi.getObjAttr("+spawnpoint|spawntags");
          if (!attr.has_value()){
            return false;
          }
          auto value = std::get_if<std::string>(&attr.value());
          if (value == NULL){
            return false;
          }
          return *value == "|onload";
        },
        .onChecked = [](bool checked) -> void {
          if (checked){
            dockConfigApi.setObjAttr("+spawnpoint|spawntags", "|onload");
          }else{
            dockConfigApi.setObjAttr("+spawnpoint|spawntags", DeleteAttribute{});
          }
        },
      },
      DockCheckboxConfig {
        .label = "Enable Spawn Tag",
        .isChecked = []() -> bool {
          auto attr = dockConfigApi.getObjAttr("+spawnpoint|spawntags");
          if (!attr.has_value()){
            return false;
          }
          auto strValue = std::get_if<std::string>(&attr.value());
          modassert(strValue, "enable spawn tag wrong type");
          auto values = split(strValue -> substr(1, strValue -> size()), ',');
          for (auto &value : values){
            if (value != "onload"){
              return true;
            }
          }
          return false;
        },
        .onChecked = [](bool checked) -> void {
          if (checked){
            dockConfigApi.setObjAttr("+spawnpoint|spawntags", "|default");
          }else{
            dockConfigApi.setObjAttr("+spawnpoint|spawntags", DeleteAttribute{});
          }
        },
      },
      DockTextboxConfig {
        .label = "Spawn Tag",
        .text = []() -> std::string {
          auto attr = dockConfigApi.getObjAttr("+spawnpoint|spawntags");
          if (!attr.has_value()){
            return "[disabled]";
          }
          auto strValue = std::get_if<std::string>(&attr.value());
          modassert(strValue, "invalid type for spawn tag");
          auto body = strValue -> substr(1, strValue -> size());
          if (body == "onload"){
            return "[disabled]";
          }
          return body; 
        },
        .onEdit = [](std::string value) -> void {
          auto attr = dockConfigApi.getObjAttr("+spawnpoint|spawntags");
          if (!attr.has_value()){
            return;
          }
          auto strValue = std::get_if<std::string>(&attr.value());
          modassert(strValue, "invalid type for spawn tag");
          auto body = strValue -> substr(1, strValue -> size());
          if (body == "onload"){
            return;
          }
          dockConfigApi.setObjAttr("+spawnpoint|spawntags", std::string("|") + value);
        }
      },
    }
  },
  */