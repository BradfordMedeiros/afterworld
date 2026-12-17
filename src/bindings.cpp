#include "./bindings.h"
#include "./resources/paths.h"
#include "./vm_scripting.h"
#include "../../ModEngine/src/package.h"

CustomApiBindings* gameapi = NULL;

Weapons weapons;
Movement movement;
Director director;
Vehicles vehicles;
std::unordered_map<objid, ArcadeInstance> arcadeInstances; 
std::unordered_map<objid, HitPoints> hitpoints = {}; 
std::unordered_map<objid, ControllableEntity> controllableEntities;
std::unordered_map<objid, Inventory> scopenameToInventory;
std::vector<LevelProgress> levelProgresses;
std::vector<Quest> quests;
std::vector<Achievement> achievements;
std::unordered_map<objid, glm::vec3> impulses;
std::set<objid> objectsInKillplane;
std::unordered_map<objid, std::set<objid>> triggerZoneIdToElements;
std::unordered_map<objid, GlassTexture> objIdToGlassTexture;
std::unordered_map<objid, Laser> lasers;
std::unordered_map<objid, GravityWell> gravityWells;
std::unordered_map<objid, TriggerColor> triggerColors;
std::unordered_map<objid, TeleportExit> teleportObjs;
std::unordered_map<objid, Powerup> powerups;
std::unordered_map<objid, LinkGunObj> linkGunObj;
StateController animationController;
OrbData orbData;
Water water;
GameTypes gametypeSystem;
AiData aiData;
Weather weather;
Waypoints waypoints;
std::set<objid> textureScrollObjIds;
AudioZones audiozones;
InGameUi inGameUi;
std::unordered_map<objid, SpinObject> idToRotateTimeAdded;
std::unordered_map<objid, EmissionObject> emissionObjects;
std::unordered_map<objid, HealthColorObject> healthColorObjects;
std::unordered_map<objid, ExplosionObj> explosionObjects;
std::optional<glm::vec3> oldGravity;  // wtf?
ArcadeApi arcadeApi;
std::unordered_map<objid, ExtraSurfaceVelocity> extraVelocity;
std::unordered_map<objid, Activatable> activateables;
std::unordered_map<objid, Breakable> breakables;
RouterHistory mainRouterHistory = createHistory();
UiMode uiMode = UiModeNone{};
extern bool showNavbar;
std::unordered_map<objid, Gem> gems;

std::optional<std::string> levelShortcutToLoad;
bool godMode = false;

struct LifeTimeObject {
  std::function<void()> fn;
  std::string hint;
};
std::unordered_map<objid, LifeTimeObject> lifetimeObjects;
std::optional<SceneRouterOptions*> currentRoute;

struct ManagedScene {
  std::optional<objid> id; 
  std::optional<objid> additionalId;
  int index;
  std::string path;
  std::optional<std::string> sceneFile;
  std::optional<std::string> activeLevel;
  GameMode gameMode = GameModeNone{};
  std::optional<std::string> modeOption;
  std::optional<std::uint64_t> scriptId;
};
struct SceneManagement {
  std::optional<ManagedScene> managedScene;
  int changedLevelFrame;
};

struct SceneRouteLoadState {
  std::string path;
  int index;
  std::vector<std::string> params;
  std::optional<SceneLoadInfo> sceneToLoad;
  std::optional<SceneLoadInfo> additionalSceneToLoad;
  std::optional<ScenarioOptions> scenarioOptions;
  std::optional<GameMode> gameMode;
  std::optional<std::string> modeOption;
  std::optional<std::string> scriptPath;
};

SceneManagement sceneManagement;
std::optional<SceneRouteLoadState> pendingSceneRouteLoad;
MovementEntityData movementEntities;
std::optional<std::string> dragSelect;
std::optional<glm::vec2> selecting;

std::optional<std::string> activeLevel;
int mainPlayerControl = 0;
std::vector<ControlledPlayer> players;

bool disableAnimation = false;
bool disableTpsMesh = false;
bool validateAnimationControllerAnimations = true;
std::unordered_map<objid, MultiOrbView> multiOrbViews;


GlobalState global { 
  .showEditor = false,
  .isFreeCam = false,
  .routeState = RouteState {
    .paused = true,
    .inGameMode = false,
    .showMouse = true,
    .forceHidePauseMenu = false,
  },
  .userRequestedPause = false,
};

void handleBreakableCollision(objid obj1, objid obj2);


void setLifetimeObject(objid id, std::function<void()> fn, std::string hint){
  std::cout << "lifetimeObject add: " << gameapi -> getGameObjNameForId(id).value() << ", hint = " << hint << std::endl;
  //modassert(lifetimeObjects.find(id) == lifetimeObjects.end(), std::string("already lifetime object: ") + lifetimeObjects.at(id).hint);
  lifetimeObjects[id] = LifeTimeObject {
    .fn = fn,
    .hint = hint,
  };
}

void setSkybox(std::string skybox){
  gameapi -> setWorldState({ 
    ObjectValue {
      .object = "skybox",
      .attribute = "texture",
      .value = skybox,
    }
  });  
}

float originalFov = 90.f;
constexpr float weaponLayerNearPlane = 0.01f;
void setZoom(float percentage, bool hideGun){
  gameapi -> setLayerState({
      StrValues {
        .target = "",
        .attribute = "fov",
        .payload = std::to_string(originalFov * percentage),
      },
  });    
  gameapi -> setLayerState({
      StrValues {
        .target = "transparency",
        .attribute = "fov",
        .payload = std::to_string(originalFov * percentage),
      },
  });    

  gameapi -> setLayerState({
      StrValues {
        .target = "no_depth",
        .attribute = "near",
        .payload = std::to_string(weaponLayerNearPlane),
      },
  });
  gameapi -> setLayerState({
      StrValues {
        .target = "no_depth",
        .attribute = "visible",
        .payload = hideGun ? "false" : "true",
      },
  });  
}


std::optional<std::string> currentWeather(){
  return weather.weatherName;
}
void changeWeather(std::optional<std::string> name){
  changeWeather(weather, name);
}

void setScenarioOptions(ScenarioOptions& options){
  gameapi -> setWorldState({ 
    ObjectValue {
      .object = "light",
      .attribute = "amount",
      .value = options.ambientLight,
    },
    ObjectValue {
      .object = "skybox",
      .attribute = "color",
      .value = options.skyboxColor,
    }
  });
  setSkybox(options.skybox);
  changeWeather(weather, (options.weather.has_value()  && options.weather.value() != "default") ? options.weather.value() : std::optional<std::string>(std::nullopt));

  defaultAudioClipPath = options.audioClipPath;

  *getChromatic() = options.chromatic;

  modlog("set scenario options: ambient", print(options.ambientLight));
  modlog("set scenario options: skyboxColor", print(options.skyboxColor));
  modlog("set scenario options: skybox", print(options.skybox));
}


SceneManagement createSceneManagement(){
  return SceneManagement {
    .managedScene = std::nullopt,
    .changedLevelFrame = 0,
  };
}

UiStateContext uiStateContext {
  .routerHistory = &mainRouterHistory,
};

struct LevelOptions {
  std::optional<std::any> hint;
};

std::optional<ActiveLevel> getActiveLevel(){
  if (!sceneManagement.managedScene.has_value()){
    return std::nullopt;
  }
  if (!sceneManagement.managedScene.value().activeLevel.has_value()){
    return std::nullopt;
  }
  auto& data = mainRouterHistory.data;
  if (data.has_value()){
    LevelOptions* value = std::any_cast<LevelOptions>(&data.value());
    modassert(value != NULL, "getActiveLevel expected LevelOptions type");
    return ActiveLevel {
      .name = sceneManagement.managedScene.value().activeLevel.value(),
      .hint = value -> hint,
    };
  }


  return ActiveLevel {
    .name = sceneManagement.managedScene.value().activeLevel.value(),
  };
}

std::optional<GameMode> getManagedSceneGameMode(){
  if (!sceneManagement.managedScene.has_value()) return std::nullopt;
  return sceneManagement.managedScene.value().gameMode;
}


void goToLevel(std::string levelShortName, std::optional<std::any> hint, bool forceReload){
  LevelOptions options {
    .hint = hint,
  };
  pushHistory({ "playing", levelShortName }, true, options, forceReload);
}

void goToLevel(std::string levelShortName){
  goToLevel(levelShortName, std::nullopt, false);
}

void resetLevel(){
  if (sceneManagement.managedScene.has_value()){
    if (sceneManagement.managedScene.value().id.has_value()){
      gameapi -> resetScene(sceneManagement.managedScene.value().id.value());
    }
    if (sceneManagement.managedScene.value().additionalId.has_value()){
      gameapi -> resetScene(sceneManagement.managedScene.value().additionalId.value());
    }
    

  }
}

void goToLink(std::string link){
  pushHistory({ "loading" }, true, std::nullopt, false);
  gameapi -> schedule(0, true, 5000, NULL, [link](void*) -> void {
    goToLevel(link, std::nullopt, false);
  });
}


std::optional<PauseOverride> pauseOverride;

bool isInGameMode2(){
  return getGlobalState().routeState.inGameMode;  
}

void setGlobalModeValues(bool isEditorMode){
  showSpawnpoints(director.managedSpawnpoints, isEditorMode);
}

void setEditorMode(){
  // this should be for all players (at least for now i guess)
  showNavbar = true;
  global.isFreeCam = false;
  global.showEditor = true;
  persistSave("settings", "show-editor", true);
  setGlobalModeValues(true);

  auto cameraTransform = gameapi -> getCameraTransform(getDefaultPlayerIndex());
  setPlayerFreeCamera(getDefaultPlayerIndex(), true);
  gameapi -> moveDefaultCameraAbs(cameraTransform.position);
  gameapi -> setDefaultCameraRotation(cameraTransform.rotation);
}

void setNormalMode(){
  showNavbar = false;

  global.isFreeCam = false;
  global.showEditor = false;
  persistSave("settings", "show-editor", false);
  setGlobalModeValues(false);

  setPlayerFreeCamera(getDefaultPlayerIndex(), false);
}

void setFreeCam(){
  showNavbar = false;
  global.isFreeCam = true;
  global.showEditor = false;
  persistSave("settings", "show-editor", false);
  setGlobalModeValues(false);

  auto cameraTransform = gameapi -> getCameraTransform(getDefaultPlayerIndex());
  setPlayerFreeCamera(getDefaultPlayerIndex(), true);
  gameapi -> moveDefaultCameraAbs(cameraTransform.position);
  gameapi -> setDefaultCameraRotation(cameraTransform.rotation);
}

void setNoClipMode(){
  bool enable = true;
  auto entityId = getEntityForPlayerIndex(getDefaultPlayerIndex());

  if (entityId.has_value()){
    if (enable){
      oldGravity = getSingleVec3Attr(entityId.value(), "physics_gravity");
      setGameObjectGravity(entityId.value(), glm::vec3(0.f, 0.f, 0.f));
      gameapi -> setSingleGameObjectAttr(entityId.value(), "physics_collision", "nocollide");

    }else{
      if(oldGravity.has_value()){
        setGameObjectGravity(entityId.value(), oldGravity.value());
        gameapi -> setSingleGameObjectAttr(entityId.value(), "physics_collision", "collide");
        oldGravity = std::nullopt;
      }
    }
  }
}

void updateState(){
  if (global.routeState.showMouse){
    gameapi -> setWorldState({
      ObjectValue {
        .object = "mouse",
        .attribute = "cursor",
        .value = "normal",
      },
    });
  }else{
    gameapi -> setWorldState({
      ObjectValue {
        .object = "mouse",
        .attribute = "cursor",
        .value = "capture",
      },
    });    
  }

  if (global.showEditor){
    gameapi -> setWorldState({ 
      ObjectValue {
        .object = "editor",
        .attribute = "disableinput",
        .value = "false",
      },
    });    
  }else if (global.isFreeCam){
    gameapi -> setWorldState({ 
      ObjectValue {
        .object = "editor",
        .attribute = "disableinput",
        .value = "camera",
      },
    });    
  }else{
    gameapi -> setWorldState({ 
      ObjectValue {
        .object = "editor",
        .attribute = "disableinput",
        .value = "true",
      },
    });  
  }

  gameapi -> setWorldState({
   ObjectValue {
     .object = "world",
     .attribute = "paused",
     .value = (global.routeState.paused || global.showEditor) ? "true" : "false",
   }
  });
  gameapi -> setUpdateDynamicBodiesPositionsBasedOnParent(global.showEditor || !global.routeState.inGameMode);

  if (sceneManagement.managedScene.has_value()){
    onModePauseToggle(sceneManagement.managedScene.value().gameMode, global.routeState.paused);
  }
}

bool disableGameInput(){
  auto shouldDisable = global.systemConfig.showConsole || !global.routeState.inGameMode || global.showEditor || global.routeState.paused || global.isFreeCam;
  return shouldDisable;
}

bool autostartMode = true;
void startMode(bool loadedScene){
  if (loadedScene){
    if (autostartMode){
      startMode(sceneManagement.managedScene.value().gameMode, sceneManagement.managedScene.value().id.value(), sceneManagement.managedScene.value().modeOption);
    }
  }else{
      startMode(sceneManagement.managedScene.value().gameMode, sceneManagement.managedScene.value().id.value(), sceneManagement.managedScene.value().modeOption);
  }
}
void stopMode(bool unloadedScene){
  if (unloadedScene){
    stopMode(sceneManagement.managedScene.value().gameMode);
  }else{
    stopMode(sceneManagement.managedScene.value().gameMode);
  }
}
bool inMode(){
  return sceneManagement.managedScene.has_value();
}

void loadSceneRoute(SceneManagement& sceneManagement, SceneRouteLoadState& route){
  if (!route.gameMode.has_value()){
    return;
  }
  std::optional<objid> sceneId;
  if (route.sceneToLoad.has_value()){
    if (route.sceneToLoad.value().additionalTokens.size() > 0){
      std::cout << "additional tokens: " << print(route.sceneToLoad.value().additionalTokens.at(0)) << std::endl;
    }else{
      std::cout << "additional tokens: " << "none" << std::endl;
    }
    sceneId = gameapi -> loadScene(route.sceneToLoad.value().sceneFile, route.sceneToLoad.value().additionalTokens, std::nullopt, {});
  }

  std::optional<objid> additionalSceneId;
  if (route.additionalSceneToLoad.has_value()){
    additionalSceneId = gameapi -> loadScene(route.additionalSceneToLoad.value().sceneFile, route.additionalSceneToLoad.value().additionalTokens, std::nullopt, {});
  }

  static ScenarioOptions defaultSettings {
    .ambientLight = glm::vec3(0.4f, 0.4f, 0.4f),
    .skyboxColor = glm::vec3(1.f, 1.f, 1.f),
    .skybox = paths::SKYBOX_DESERT_DIRECTORY,
    .weather = std::nullopt,
  };
  setScenarioOptions(route.scenarioOptions.has_value() ? route.scenarioOptions.value() : defaultSettings);

  sceneManagement.managedScene = ManagedScene {
    .id = sceneId,
    .additionalId = additionalSceneId,
    .index = route.index,
    .path = route.path,
    .sceneFile = route.sceneToLoad.value().sceneFile,
    .activeLevel = route.params.size() > 0 ? route.params.at(0) : std::optional<std::string>(std::nullopt),
    .gameMode = route.gameMode.value(),
    .modeOption = route.modeOption,
  };
  sceneManagement.changedLevelFrame = gameapi -> currentFrame();
  modlog("router scene route load", sceneManagement.managedScene.value().path);
  startMode(true);
  if (route.scriptPath.has_value()){
    const auto& path = route.scriptPath.value();
    try {
      if (!fileExistsFromPackage(path)){
        std::cerr << "Level script not found: " << path << std::endl;
      }else{
        auto binary = gameapi -> compileToBinary(readFileOrPackage(path));
        if (binary.has_value()){
          sceneManagement.managedScene->scriptId = gameapi -> startVmFromBinary(std::move(binary.value()));
        }else{
          std::cerr << "Failed to compile level script: " << path << std::endl;
        }
      }
    } catch (const std::exception& error) {
      std::cerr << "Failed to start level script " << path << ": " << error.what() << std::endl;
    }
  }
}

void onSceneRouteChange(SceneManagement& sceneManagement, std::string& currentPath, bool forceLoad){
  modlog("router scene route", std::string("path is: ") + currentPath);

  int currentIndex = 0;
  std::vector<std::string> params;
  auto router = getSceneRouter(currentPath, &currentIndex, &params);
  modlog("router scene route, router, has router = ", print(router.has_value()));
  SceneRouteLoadState route {
    .path = currentPath,
    .index = currentIndex,
    .params = params,
  };

  int matchedRouterOption = 0;
  auto routerOptions = getRouterOptions(currentPath, &matchedRouterOption);
  currentRoute = routerOptions;

  modassert(routerOptions.has_value(), std::string("no router options for: ") + currentPath);
  modlog("router", std::string("matched router option: ") + std::to_string(matchedRouterOption));

  if (router.has_value() && router.value() -> scene.has_value()){
    route.sceneToLoad = router.value() -> scene.value()(params);
    modlog("router scene route load", route.sceneToLoad.value().sceneFile);
    route.gameMode = router.value() -> getGameMode(params);
    if (params.size() > 0){
      for (const auto& level : getRawLevelData()){
        if (level.shortcut == params.at(0)){
          route.modeOption = level.modeOption;
          route.scriptPath = level.scriptPath;
          break;
        }
      }
    }
  }
  if (router.has_value() && router.value() -> additionalScene.has_value()){
    route.additionalSceneToLoad = router.value() -> additionalScene.value()(params);
    modlog("router scene route load additional", route.sceneToLoad.value().sceneFile);
  }
  if (router.has_value() && router.value() -> scenarioOptions.has_value()){
    route.scenarioOptions = router.value() -> scenarioOptions.value()(params);
  }

  // This is kind of weird now since can load things with additional tokens.  Maybe should be aware of the level name or something? 
  bool currentSceneFileLoaded = route.sceneToLoad.has_value() && sceneManagement.managedScene.has_value() && sceneManagement.managedScene.value().sceneFile.has_value() && sceneManagement.managedScene.value().sceneFile.value() == route.sceneToLoad.value().sceneFile;

  if (sceneManagement.managedScene.has_value()){
    if (!forceLoad && (router.has_value() && sceneManagement.managedScene.value().index == currentIndex && currentSceneFileLoaded)){
      modlog("router scene route", "already loaded, returning");
      return;
    }else{
      modlog("router scene route unload", sceneManagement.managedScene.value().path);
      if (sceneManagement.managedScene->scriptId.has_value()){
        gameapi -> destroyScript(sceneManagement.managedScene->scriptId.value());
      }
      if (sceneManagement.managedScene.value().id.has_value()){
        stopMode(true);
        auto sceneFileName = gameapi -> listSceneFiles(sceneManagement.managedScene.value().id.value()).at(0);
        auto sceneName = gameapi -> sceneNameById(sceneManagement.managedScene.value().id.value());
        modlog("router scene route unloading", std::to_string(sceneManagement.managedScene.value().id.value()) + std::string(" ") + print(sceneName) + std::string(" ") + sceneFileName);
        gameapi -> unloadScene(sceneManagement.managedScene.value().id.value());
      }
      if (sceneManagement.managedScene.value().additionalId.has_value()){
        gameapi -> unloadScene(sceneManagement.managedScene.value().additionalId.value());
      }


      sceneManagement.managedScene = std::nullopt;
      sceneManagement.changedLevelFrame = gameapi -> currentFrame();
      pendingSceneRouteLoad = std::move(route);
      return;
    }
  }

  pendingSceneRouteLoad = std::move(route);
  return;
}

void handleRouteChanged(bool forceLoad){
  auto currentPath = fullHistoryStr(mainRouterHistory);
  modlog("routing", std::string("scene route registerOnRouteChanged: , new route: ") + currentPath);

  getUiSettings() -> showGameSettings = currentPath == "mainmenu/settings/";
  getUiSettings() -> showMainMenu = currentPath == "mainmenu/";
  getUiSettings() -> showLevelSelect = currentPath == "mainmenu/levelselect/";

  onSceneRouteChange(sceneManagement, currentPath, forceLoad);
}

std::optional<objid> activeSceneForSelected(){
  if(sceneManagement.managedScene.has_value() && sceneManagement.managedScene.value().id.has_value()){
    return sceneManagement.managedScene.value().id.value();
  }

  auto selected = gameapi -> selected();
  if (selected.size() == 0){
    return std::nullopt;
  }
  auto selectedId = gameapi -> selected().at(0);
  auto sceneId = gameapi -> listSceneId(selectedId);
  return sceneId;
}


void objectRemoved(objid idRemoved){
  for (auto& controlledPlayer : getPlayers()){
    if (controlledPlayer.entityId.has_value() && controlledPlayer.entityId.value() == idRemoved){
      controlledPlayer.entityId = std::nullopt;
    }
    if (controlledPlayer.activePlayerManagedCameraId.has_value() && controlledPlayer.activePlayerManagedCameraId.value() == idRemoved){
      controlledPlayer.activePlayerManagedCameraId = std::nullopt;
    }
    if (controlledPlayer.tempCamera.has_value() && controlledPlayer.tempCamera.value() == idRemoved){
      controlledPlayer.tempCamera = std::nullopt;
    }
  }

  onRemoveEntity(idRemoved);

  onObjectRemovedWater(water, idRemoved);
  
  handleTagsOnObjectRemoved(idRemoved);


  removeCameraFromOrbView(idRemoved);
  removeCameraFromMultiOrbView(idRemoved);
  handleOrbUiRemoved(idRemoved);
  
  onObjRemoved(aiData, idRemoved);

  removeSurfaceModifier(idRemoved);
  handleRemoveKillplaneCollision(idRemoved);
  handleOnTriggerRemove(idRemoved);

  maybeResetActivatableObject(idRemoved);
}

bool userCanTogglePause = true;
void setCanTogglePause(bool canPause){
  userCanTogglePause = canPause;
}

void onKeyCallback(int32_t id, void* data, int key, int scancode, int action, int mods, int playerIndex){
  ControlledPlayer& controlledPlayer = getControlledPlayer(playerIndex);

  onPressKeyRhythm(key, action);
  if (action == 1){

    auto playerId = controlledPlayer.entityId;
    if (isPauseKey(key) && userCanTogglePause){
      getGlobalState().userRequestedPause = !getGlobalState().userRequestedPause;
    } 
    if (isTeleportButton(key) && !isPaused()){
      // this probably should be aware of the bounds, an not allow to clip into wall for example
      // maybe raycast down, and then set the position so it fits 
      auto teleportPosition = getTeleportPosition();
      if (controlledPlayer.entityId.has_value() && !isEntityControlDisabled(getEntityForPlayerIndex(playerIndex).value()) && teleportPosition.has_value()){
        handleTeleport(controlledPlayer.entityId.value(), teleportPosition.value().id);
        gameapi -> removeByGroupId(teleportPosition.value().id);
      }
    }
    if (isExitTerminalKey(key)){
      showTerminal(std::nullopt);
    }

    onInGameUiKeyCallback(key, scancode, action, mods);
  }
  handleHotkey(key, action);


  if (key == '-' && action == 0){
    setEntityNextForPlayerIndex(0);
  }
  if (key == '=' && action == 0){
    observeEntityNext(0);
  }

  if (!isPaused()){
    onVehicleKey(vehicles, key, action);
  }

  if (controlledPlayer.entityId.has_value() && !isEntityControlDisabled(getEntityForPlayerIndex(playerIndex).value())){
    if (!(isPaused() || disableGameInput())){
      onWeaponsKeyCallback(getWeaponState(weapons, controlledPlayer.entityId.value()), key, action, controlledPlayer.entityId.value());
    }
  }
  if (controlledPlayer.entityId.has_value() && !isEntityControlDisabled(getEntityForPlayerIndex(playerIndex).value())){
    if (!(isPaused() || disableGameInput())){
      onMovementKeyCallback(movementEntities, movement, controlledPlayer.entityId.value(), key, action, controlledPlayer.viewport);
    }
  }

  if (key == 'Q' && action == 0) { 
    printWorldInfo(aiData.worldInfo);
    if (controlledPlayer.entityId.has_value() && !isEntityControlDisabled(getEntityForPlayerIndex(playerIndex).value())){
      setEntityInShootingMode(controlledPlayer.entityId.value(), !isEntityInShootingMode(controlledPlayer.entityId.value()).value());
    }
  }

  debugOnKey(key, scancode, action, mods);

  auto playerEntity = getEntityForPlayerIndex(playerIndex);
  if (playerEntity.has_value()){
    if (isInteractKey(key) && (action == 1) && isEntityFocusArcade(playerEntity.value()).value()){
      auto entity = getEntityForPlayerIndex(playerIndex).value();
      setEntityFocusArcade(std::nullopt, entity);
    }
  }

  onKeyArcade(key, scancode, action, mods);
  gametypesOnKey(gametypeSystem, key, scancode, action, mods);

  if (isInteractKey(key) && (action == 1) && controlledPlayer.entityId.has_value()){
    entityActionVehicle(controlledPlayer.entityId.value());
  }

  //auto selectedOrb = handleOrbControls(orbData, key, action);
  //for (auto& [cameraId, multiOrbView] : multiOrbViews){
  //  auto level = onModeOrbSelect(multiOrbView, selectedOrb);
  //  if (level.has_value()){
  //    goToLevel(level.value());
  //    modassert(false, "go to level from orb called");
  //  }
  //}
 
  if (isJumpKey(key) && action == 1){
    gameapi -> sendNotifyMessage("advance", true);
    return;
  }
}

void onMouseCallback(objid id, void* data, int button, int action, int mods, int playerIndex){
  onInGameUiMouseCallback(uiStateContext, inGameUi, button, action, getGlobalState().control.lookAtId /* this needs to come from the texture */);
  onMouseClickArcade(button, action, mods);
  onVehicleMouseClick(vehicles, button, action, mods);

  modlog("input", std::string("on mouse down: button = ") + std::to_string(button) + std::string(", action = ") + std::to_string(action));

  if (button == 1){
    if (action == 0){
      selecting = std::nullopt;
      getGlobalState().control.rightMouseDown = false;
    }else if (action == 1){
      selecting = glm::vec2(getGlobalState().control.xNdc, getGlobalState().control.yNdc);
      getGlobalState().control.rightMouseDown = true;
      if (false){
        auto entityId = getEntityForPlayerIndex(playerIndex);
        raycastFromCameraAndMoveTo(movementEntities, entityId.value(), 0);
      }
      nextTerminalPage();
    }
  }else if (button == 0){
    if (action == 0){
      getGlobalState().control.leftMouseDown = false;
    }else if (action == 1){
      getGlobalState().control.leftMouseDown = true;
      prevTerminalPage();
    }
  }else if (button == 2){
    if (action == 0){
      getGlobalState().control.middleMouseDown = false;
    }else if (action == 1){
      getGlobalState().control.middleMouseDown = true;
    }
  }

  ControlledPlayer& controlledPlayer = getControlledPlayer(playerIndex);
  if (controlledPlayer.entityId.has_value()){
    if (!isPaused() && !disableGameInput() && !isEntityControlDisabled(getEntityForPlayerIndex(playerIndex).value())){
      onMovementMouseButtonCallback(movementEntities, movement, controlledPlayer.entityId.value(), button, action, playerIndex);
    }
    static float selectDistance = querySelectDistance();
    if (!isPaused() && !disableGameInput() && !isEntityControlDisabled(getEntityForPlayerIndex(playerIndex).value())){
      auto uiUpdate = onWeaponsMouseCallback(getWeaponState(weapons, controlledPlayer.entityId.value()), button, action, controlledPlayer.entityId.value(), selectDistance);
      if (uiUpdate.zoomAmount.has_value()){
        if (!entityInVehicle(controlledPlayer.entityId.value())){
          setEntityZoom(controlledPlayer.entityId.value(), uiUpdate.zoomAmount.value());
        }
      }
    }
  }
}

void onMouseMoveCallback(objid id, void* data, double xPos, double yPos, float xNdc, float yNdc, int playerPort){ 
  onInGameUiMouseMoveCallback(inGameUi, xPos, yPos, xNdc, yNdc);
  onMouseMoveArcade(xPos, yPos, xNdc, yNdc);

  float movementX = xNdc - getGlobalState().control.xNdc;
  float movementY = yNdc - getGlobalState().control.yNdc;
  getGlobalState().control.xNdc = xNdc;
  getGlobalState().control.yNdc = yNdc;
  getGlobalState().control.mouseVelocity = glm::vec2(xPos, yPos);

  { // per player code
    auto playerIndex = playerPort;
    ControlledPlayer& controlledPlayer = getControlledPlayer(playerIndex);
    if (controlledPlayer.entityId.has_value() && !isPaused() && !disableGameInput() && !isEntityControlDisabled(getEntityForPlayerIndex(playerIndex).value())){
      controlledPlayer.lookVelocity = glm::vec2(movementX, movementY);
    }
    if (controlledPlayer.entityId.has_value() && !isEntityControlDisabled(getEntityForPlayerIndex(playerIndex).value())){
      //glm::vec2 smoothedMovement = smoothVelocity(glm::vec2(xPos, yPos));
      glm::vec2 smoothedMovement = glm::vec2(xPos, yPos);

      if (!(isPaused() || disableGameInput())){
        onMovementMouseMoveCallback(movementEntities, movement, controlledPlayer.entityId.value(), smoothedMovement.x, smoothedMovement.y, playerIndex);
      }

    }

    applyUiMovementByPlayerIndex(playerIndex, glm::vec2(movementX, movementY));
  }
}

void onTranslateController(objid id, void* data){
  auto info = gameapi -> getControlInfo(0);     
  if (info.has_value()){
    ControlInfo2& controls = info.value();
    auto keycallbacks = remapFrameToKeys(0, controls);
    for (auto& keycallback : keycallbacks){
      onKeyCallback(id, data, keycallback.key, keycallback.scancode, keycallback.action, keycallback.mods, keycallback.playerPort);
    }
    auto mouseCallbacks = remapFrameToMouse(0, controls);
    for (auto& mouseCallback : mouseCallbacks){
      onMouseCallback(id, data, mouseCallback.button, mouseCallback.action, mouseCallback.mods, mouseCallback.playerPort);
    }
    float deadzone = 0.15f;
    float rightStickX = controls.thisFrame.axisInfo.rightStickX;
    float rightStickY = controls.thisFrame.axisInfo.rightStickY;
    if (rightStickX < deadzone && rightStickX > (-1 * deadzone)){
      rightStickX = 0.f;
    }
    if (rightStickY < deadzone && rightStickY > (-1 * deadzone)){
      rightStickY = 0.f;
    }
    float sensitivity = 10.f;
    if (controls.thisFrame.buttonInfo.rightStick){
      sensitivity = 2.f;
    }
    onMouseMoveCallback(id, data, sensitivity * rightStickX, sensitivity * -1 * rightStickY, 0.f, 0.f, 0.f);
  }
}

void drawScreenspaceGrid(int numCells){
  float numLines = numCells - 1;
  float ndiSpacePerLine = 1.f / numCells;

  for (int y = 0; y < numLines; y ++){
    float unitLineNdi = ndiSpacePerLine * (y + 1);
    float ndiY = (unitLineNdi * 2.f) - 1.f;
    gameapi -> drawLine2D(glm::vec3(-1.f, ndiY, 0.f), glm::vec3(1.f, ndiY, 0.f), false, glm::vec4(0.f, 0.f, 1.f, 1.f), std::nullopt, true, std::nullopt, std::nullopt, std::nullopt);
    //modlog("drawscreenspace", std::string("draw line: - ") + std::to_string(unitLineNdi));
  }
  for (int x = 0; x < numLines; x ++){
    float unitLineNdi = ndiSpacePerLine * (x + 1);
    float ndiX = (unitLineNdi * 2.f) - 1.f;
    gameapi -> drawLine2D(glm::vec3(ndiX, -1.f, 0.f), glm::vec3(ndiX, 1.f, 0.f), false, glm::vec4(0.f, 0.f, 1.f, 1.f), std::nullopt, true, std::nullopt, std::nullopt, std::nullopt);
    //modlog("drawscreenspace", std::string("draw line: - ") + std::to_string(unitLineNdi));
  }
}



void changeUiMode(UiMode newUiMode){
  uiMode = newUiMode;

  auto uiModeNone = std::get_if<UiModeNone>(&uiMode);
  auto uiModeFps = std::get_if<FpsModeUi>(& uiMode);
  auto uiModeBall = std::get_if<BallModeUi>(&uiMode);
  auto uiModeLiveMenu = std::get_if<LiveMenu>(&uiMode);
  auto uiModeGameOver = std::get_if<GameOverUi>(&uiMode);

  if (uiModeGameOver){
    getUiSettings() -> showDeadMenu = true;
  }else {
    getUiSettings() -> showDeadMenu = false;
  }

  if (uiModeLiveMenu){
    getUiSettings() -> liveMenu = LiveMenuFn {
      .liveMenu = uiModeLiveMenu,
    };
  }else{
    getUiSettings() -> liveMenu = std::nullopt;
  }

  if (uiModeBall){
    getUiSettings() -> ballModeUi = uiModeBall;
  }else{
    getUiSettings() -> ballModeUi = NULL;
  }

}




CScriptBinding afterworldMainBinding(CustomApiBindings& api, const char* name){
  auto binding = createCScriptBinding(name, api);
  if (getArgEnabled("help")){
    printGameOptionsHelp();
    exit(0);
  }

  binding.create = [](std::string scriptname, objid id, objid sceneId, bool isServer, bool isFreeScript) -> void* {
    weapons = createWeapons();
    movement =  createMovement();
    director = createDirector();
    vehicles = createVehicles();
    animationController  = createStateController();
    arcadeApi = createArcadeApi();

    sceneManagement = createSceneManagement();
    movementEntities = MovementEntityData {};
    selecting = std::nullopt;

    gameapi -> setLayerState({
      StrValues {
        .target = "no_depth",
        .attribute = "near",
        .payload = std::to_string(weaponLayerNearPlane),
      },
    });

    addPlayerPort(0);

    {
        auto args = gameapi -> getArgs();
        if (args.find("godmode") != args.end()){
          godMode = true;
        }
        global.showEditor = getSaveBoolValue("settings", "show-editor", false);
        if (global.showEditor){
          setEditorMode();
        }
        global.systemConfig.showKeyboard = getSaveBoolValue("settings", "show-keyboard", false);
    }

    dragSelect = std::nullopt;

    levelProgresses = loadLevelProgress();
    quests = loadQuests();
    achievements = loadAchievements();

    auto args = gameapi -> getArgs();
    auto exportSteam = args.find("export-steam");
    if (exportSteam != args.end()){
      const bool exportedAchievements = exportSteamAchievementData(exportSteam->second);
      const bool exportedPresence = exportSteamPresenceData(exportSteam->second);
      exit(exportedAchievements && exportedPresence ? 0 : 1);
    }

    if (args.find("dragselect") != args.end()){
      dragSelect = args.at("dragselect");
      modlog("bindings", std::string("drag select value: ") + dragSelect.value());
    }

    if (args.find("coop") != args.end()){
      addPlayerPort(1);
    }

    if (getArgEnabled("debug-shoot")){
      setDrawDebugVector(true);
    }

    if (args.find("uiselection-texture") != args.end()){
      setShowSelectionTexture(true);
    }
    if (getArgEnabled("no-animation")){
      disableAnimation = true;
    }

    disableTpsMesh = getArgEnabled("no-mesh-tp");
    validateAnimationControllerAnimations = getArgEnabled("validate-animation");


    initControls();
    initImGuiGameUi();

    if (hasOption("config-server") && hasOption("config-connected") && hasOption("remote-mod")){
      auto configUrl = getArgOption("config-server");
      auto modpath = configUrl + getArgOption("remote-mod");
      modlog("remote mod load start", modpath);
      bool success = gameapi -> downloadFile(modpath, "../afterworld/mods/modfile");
      modlog("remote mod load success", modpath);

      gameapi -> mountPackage("../afterworld/mods/modfile");
    }
    
    if (hasOption("level")){
      levelShortcutToLoad = getArgOption("level");;
    }else if (args.find("route") == args.end()){
      pushHistory({ "mainmenu" }, true);
    }
    
    loadDialogTree();

    loadSoundSettings();
    ensureMixedSoundsLoaded(gameapi -> rootSceneId());
    
    gametypeSystem = createGametypes();
    aiData = createAiData();
    maybeSpawnLightFromArgs();

    loadAllMaterials(gameapi -> rootSceneId());
    loadParticleEmitters(gameapi -> rootSceneId());
  
    addAnimationController(animationController);

    handleOnAddedTagsInitial(); // not sure i actually need this since are there any objects added?
    generateWaterMesh();
        
    if (hasOption("arcade")){
      addArcadeType(-1, getArgOption("arcade"), std::nullopt);
    }
    
    return NULL;
  };

  binding.remove = [&api] (std::string scriptname, objid id, void* data) -> void {
    removeAllMovementCores();  // is this pointless?
  };

  binding.onFrame = [](int32_t id, void* data) -> void {
    auto& routeHistory = mainRouterHistory;
    if (routeHistory.routeChangedForceReload.has_value()){
      auto forceReload = routeHistory.routeChangedForceReload.value();
      routeHistory.routeChangedForceReload = std::nullopt;
      pendingSceneRouteLoad = std::nullopt;
      handleRouteChanged(forceReload);
      std::cout << "route change: skipped frame" << std::endl;
      return;
    }else if (pendingSceneRouteLoad.has_value()){
      auto route = std::move(pendingSceneRouteLoad.value());
      pendingSceneRouteLoad = std::nullopt;
      loadSceneRoute(sceneManagement, route);
    }
    // CONTROLS ///////////////////////////
    gameapi -> idAtCoordAsync(getGlobalState().control.xNdc, getGlobalState().control.yNdc, false, std::nullopt, [](std::optional<objid> selectedId, glm::vec2 texCoordUv) -> void {
      getGlobalState().control.selectedId = selectedId;
      getGlobalState().control.texCoordUv = texCoordUv;
      //modlog("texcoord", print(glm::vec2(texCoordUv)));
    });
    gameapi -> idAtCoordAsync(0.f, 0.f, false, std::nullopt, [](std::optional<objid> selectedId, glm::vec2 texCoordUv) -> void {
      getGlobalState().control.lookAtId = selectedId;
      getGlobalState().control.texCoordUvView = texCoordUv;
    });

    auto ndiCoord = uvToNdi(getGlobalState().control.texCoordUvView);
    if (dragSelect.has_value() && selecting.has_value()){
      //selectWithBorder(gameState -> selecting.value(), glm::vec2(getGlobalState().xNdc, getGlobalState().yNdc));
    }

    onTranslateController(id, data);

    if (currentRoute.has_value()){
      auto interactState = currentRoute.value() -> getInteract();
      getGlobalState().routeState = RouteState{
        .paused = interactState.paused || getGlobalState().userRequestedPause,
        .inGameMode = interactState.inGameMode,
        .showMouse = interactState.showMouse || getGlobalState().userRequestedPause,
        .forceHidePauseMenu = interactState.forceHidePauseMenu,
      };
    }

    bool onMainMenu = getUiSettings() -> showLevelSelect || getUiSettings() -> showGameSettings || getUiSettings() -> showMainMenu;
    getUiSettings() -> showPauseMenu = global.routeState.paused && !global.systemConfig.showConsole && !onMainMenu && !global.routeState.forceHidePauseMenu;
    getUiSettings() -> showConsole = global.systemConfig.showConsole;
    getUiSettings() -> showFpsHud = true;
    getUiSettings() -> showTerminal = getTerminalConfig().has_value();




    updateState();

    if (levelShortcutToLoad.has_value()){
      goToLevel(levelShortcutToLoad.value(), std::nullopt, false);
      levelShortcutToLoad = std::nullopt;
    }

    // CORE LOGIC ///////////////////////// 
    // This has some mixed logic with ui stuff and some non core stuff
    std::vector<EntityUpdate> entityUpdates;
    //////// needs multiviewport work ///////////////////////////////

    if (isInGameMode2()){
      if (!isPaused()){
        onVehicleFrame(vehicles, getControlParamsByPort(movement, 0));
      }

      ControlledPlayer& controlledPlayer = getControlledPlayer(getDefaultPlayerIndex());
      if (controlledPlayer.entityId.has_value() && !isEntityControlDisabled(getEntityForPlayerIndex(getDefaultPlayerIndex()).value())){
        std::vector<MovementActivePlayer> activePlayers;

        for (auto& player : getPlayers()){
          if (!player.entityId.has_value()){
            continue;
          }
          activePlayers.push_back(MovementActivePlayer {
            .activeId = player.entityId.value(),
            .playerPort = player.viewport,
          });
        }

        auto uiUpdate = onMovementFrame(movementEntities, movement, isEntityGunIronsight, disableTpsMesh, entityUpdates, activePlayers);
        setUiSpeed(
          uiUpdate.velocity,
          false ? uiUpdate.lookVelocity : std::nullopt,
          uiUpdate.speed,
          uiUpdate.maxSpeedReached,
          uiUpdate.canJump,
          uiUpdate.canAirDash,
          uiUpdate.groundSliding
        );
      }

      impulses = {};

      std::vector<WeaponsUiUpdate> uiUpdates;
      if (controlledPlayer.entityId.has_value() && !isPaused() && !isEntityControlDisabled(getEntityForPlayerIndex(getDefaultPlayerIndex()).value())){
        auto alive = isEntityAlive(getEntityForPlayerIndex(getDefaultPlayerIndex()).value()).value();
        uiUpdates = onWeaponsFrame(weapons, controlledPlayer.entityId.value(), controlledPlayer.lookVelocity, getEntityVelocity(getEntityForPlayerIndex(getDefaultPlayerIndex()).value()), getWeaponEntityData, 
          [](objid id) -> objid {
            ControlledPlayer& controlledPlayer = getControlledPlayer(getDefaultPlayerIndex());
            return controlledPlayer.activePlayerManagedCameraId.value();  // kind of wrong, but i think, kind of right in practice
          }, 
          ThirdPersonWeapon {
            .getWeaponParentId = [](objid id) -> std::optional<objid> {
              auto children = gameapi -> getChildrenIdsAndParent(id);
              for (auto childId : children){
                auto name = gameapi -> getGameObjNameForId(childId).value();
                if (stringEndsWith(name, "RightHand")){
                  return childId;
                }
              }
              return std::nullopt;
            },
          },
          !alive,
          alive
        );
      }

      for (auto& uiUpdate : uiUpdates){
        auto raycastId = uiUpdate.raycastId;
        auto entityId = getEntityForPlayerIndex(getDefaultPlayerIndex()).value();
        auto shouldDrawEnterText = updateEntityLookAt(entityId, raycastId);
        if (shouldDrawEnterText){
          gameapi -> drawText("Press E to enter", 0.f, 0.f, 8, false, std::nullopt, std::nullopt, true, std::nullopt, std::nullopt, std::nullopt, std::nullopt);
        }
        setShowActivate(uiUpdate.showActivateUi);

        if (uiUpdate.ammoInfo.has_value()){
          setUIAmmoCount(uiUpdate.ammoInfo.value().currentAmmo, uiUpdate.ammoInfo.value().totalAmmo);
          DeliverAmmoMessage ammoArcadeMessage {
            .ammo = uiUpdate.ammoInfo.value().currentAmmo,
          };
          std::any value = ammoArcadeMessage;
          onMessageArcade(value);
        }else{
          setUIAmmoCount(0, 0);
        }
        if (uiUpdate.bloomAmount.has_value()){
          auto entityId = getEntityForPlayerIndex(getDefaultPlayerIndex());
          drawBloom(entityId.value(), entityId.value(), -1.f, uiUpdate.bloomAmount.value()); // 0.002f is just a min amount for visualization, not actual bloom
        }
        modlog("current weapon", uiUpdate.currentGunName.has_value() ? *uiUpdate.currentGunName.value() : "");
        setUiWeapon(uiUpdate.currentGunName.has_value() ? *uiUpdate.currentGunName.value() : std::optional<std::string>(std::nullopt));

        if (uiUpdate.didFire){
          modlog("ui update", "fire gun");
          float magnitude = static_cast<int>(std::rand()) % 5;
          applyScreenshakeByPlayerIndex(getDefaultPlayerIndex(), glm::vec3(magnitude * glm::cos(std::rand()), magnitude * glm::cos(std::rand()), 0.f));
        }else{
          setUIAmmoCount(0, 0);
          setUiWeapon(std::nullopt);
        }

      }
    }

    auto cameraPos = gameapi -> getCameraTransform(getDefaultPlayerIndex());

    /// GENERAL UPDATES
    {
      onWeatherFrame(weather);
      tickCutscenes2();
      if (isInGameMode2()){
        handleEntitiesOnRails(id, gameapi -> rootSceneId());
        handleDirector(director);
        //handleEntitiesRace();
        onFrameWater(water, isPaused());
        if (!hasOption("no-ai")){
          static bool showAi = getArgEnabled("ai-debug");
          onFrameAi(aiData, showAi);
        }
        onFrameDaynight();
        onGametypesFrame(gametypeSystem);

        onTagsFrame();
        handleOrbViews(orbData);
        
        doStateControllerAnimations(validateAnimationControllerAnimations, disableAnimation);
  
        /// temp code 
        // TODO multiviewport sound
        ensureAmbientSound(cameraPos.position, sceneManagement.changedLevelFrame, sceneManagement.managedScene.has_value());
        onRhythmFrame();
      }
      debugOnFrame();
    }

    // UI UPDATES //////////////////
    {
      drawAllCurves(id);
      if (isInGameMode2()){
        for (auto& player : getPlayers()){
          auto playerPosition = getEntityPositionByPlayerIndex(player.viewport);
          if (playerPosition.has_value()){
            drawWaypoints(waypoints, playerPosition.value());
          }
        }
        drawWaterOverlay(isInGameMode2(), cameraPos.position);
  
        setUiGemCount(GemCount {
          .currentCount = numberOfCrystals(std::nullopt),
          .totalCount = totalCrystals(std::nullopt),
        });
      }
    
      //std::optional<glm::vec2> mainUiCursorCoord = glm::vec2(getGlobalState().xNdc, getGlobalState().yNdc);
      std::optional<glm::vec2> mainUiCursorCoord;

      bool disableUiContent = !inMode();

      onInGameUiFrame(uiStateContext, inGameUi, std::nullopt, ndiCoord);
    
      onAlertFrame(getGlobalState().showEditor);
      if (getGlobalState().systemConfig.showScreenspaceGrid){
         drawScreenspaceGrid(10);
      }

      if (getGlobalState().systemConfig.showKeyboard){
        drawInputVisualization();
      }

      // this draws a cursor at the pointer
      if (false){
        const glm::vec2 cursorSizeNdi(0.1f, 0.1f);
        gameapi->drawRect(getGlobalState().control.xNdc, getGlobalState().control.yNdc , cursorSizeNdi.x, cursorSizeNdi.y, false, glm::vec4(1.f, 1.f, 1.f, 1.f), std::nullopt, true, std::nullopt, paths::UI_CROSSHAIR, ShapeOptions { .zIndex = 6 });
      }
      


      if (isInGameMode2()){
        std::optional<UiHealth> uiHealth;
        {
          for (auto& player : getPlayers()){
            auto activePlayer = getEntityForPlayerIndex(player.viewport);
            if (activePlayer.has_value()){
              auto health = getHealth(activePlayer.value());
              if (health.has_value()){
                uiHealth = UiHealth {
                  .health = health.value().current,
                  .totalHealth = health.value().total,
                };
              }
            }
            setUiHealth(player.viewport, uiHealth);
          }
        }
      }
    }

    // ARCADE ///////////////
    if (isInGameMode2()){
      updateArcade();
      drawArcade();  
    }

    // POST UPDATE STATEKEEPING //////////////////////
    for (auto &update : entityUpdates){
      if (update.pos.has_value()){
        gameapi -> setGameObjectPosition(update.id, update.pos.value(), true, Hint { .hint = update.posHint });  
      }
      if (update.rot.has_value()){
        gameapi -> setGameObjectRot(update.id, update.rot.value(), true, Hint { .hint = update.rotHint });
      }
    }
    
    std::set<objid> lifetimeIdsToRemove;
    for (auto &[id, lifetimeObject] : lifetimeObjects){
      if (!gameapi -> gameobjExists(id)){
        lifetimeObject.fn();
        lifetimeIdsToRemove.insert(id);
      }
    }
    for (auto id : lifetimeIdsToRemove){
      std::cout << "lifetimeObject rm: hint = " << lifetimeObjects.at(id).hint << std::endl;
      lifetimeObjects.erase(id);
    }
    lifetimeIdsToRemove = {};
  };

  binding.onFrameAfterUpdate = [](int32_t id, void* data) -> void {
    modlog("onFrameAfterUpdate", "late frame update");

    onGametypesAfterFrame(gametypeSystem);

    auto& allPlayers = getPlayers();
    for (auto& player : allPlayers){
      auto activePlayer = player.entityId;
      auto thirdPersonCamera = getCameraForThirdPerson(player.viewport);

      if (activePlayer.has_value()){
        auto id = activePlayer.value();
        updateScreenshakeByPlayerIndex(player.viewport);
        updateUiScreenshakeByPlayerIndex(player.viewport);
        updateUiMovementByPlayerIndex(player.viewport);

        if (movementEntities.movementEntities.find(id) == movementEntities.movementEntities.end()){
          continue;
        }

        ControllableEntity& controllableEntity = controllableEntities.at(id);
        MovementEntity& movementEntity = movementEntities.movementEntities.at(id);
        if (weapons.idToWeapon.find(id) != weapons.idToWeapon.end()){
          updateThirdPersonGunBackMount(getWeaponState(weapons, id).weaponValues, id, movementEntity.managedCamera.thirdPersonMode && movementEntity.movementState.alive && !isPaused());
        }

        if (thirdPersonCamera.has_value()){
          auto controllable = getActiveControllable(player.viewport);
          if (controllable.value() -> vehicle.has_value()){
            auto vehiclePos = gameapi -> getGameObjectPos(controllable.value() -> vehicle.value(), true, "[gamelogic] lateUpdate - vehicle camera pos");
          
            auto vehicleRot = gameapi -> getGameObjectRotation(controllable.value() -> vehicle.value(), true, "[gamelogic] lateUpdate - vehicle camera rot");
            auto offsetRot = quatFromDirection(glm::vec3(0.f, -1.f, -2.f));
            auto finalRot = vehicleRot * offsetRot;

            auto cameraOffset = finalRot * glm::vec3(0.f, 0.f, 10.f);

            auto thirdPerson = lookThirdPersonCalc(vehicles.vehicles.at(controllable.value() -> vehicle.value()).state.managedCamera, controllable.value() -> vehicle.value(), false);
            glm::vec3 screenShake = thirdPerson.rotation * controllableEntity.shakeOffset;

            std::cout << "screen shake: " << print(controllableEntity.shakeOffset) << std::endl;

            gameapi -> setGameObjectPosition(thirdPersonCamera.value(), thirdPerson.position + screenShake, true, Hint { .hint = "[gamelogic] lateUpdate - set vehicle camera" });
            gameapi -> setGameObjectRot(thirdPersonCamera.value(), thirdPerson.rotation, true, Hint { .hint = "[gamelogic] lateUpdate - set vehicle camera" });

            return;
          }

          if (movementEntity.managedCamera.thirdPersonMode){
            auto thirdPersonInfo = lookThirdPersonCalc(movementEntity.managedCamera, id, false);
            glm::vec3 screenShake = thirdPersonInfo.rotation * controllableEntity.shakeOffset;
            gameapi -> setGameObjectPosition(thirdPersonCamera.value(), thirdPersonInfo.position + screenShake, true, Hint { .hint = "[gamelogic] onMovementFrame1" });
            gameapi -> setGameObjectRot(thirdPersonCamera.value(), thirdPersonInfo.rotation, true, Hint { .hint = "[gamelogic] onMovementFrame2 rot" });        
          }else{
            auto rotation = weaponLookDirection(movementEntity.movementState);
            auto playerPos = gameapi -> getGameObjectPos(movementEntity.playerId, true, "[gamelogic] onMovementFrame - entity pos for set first person camera");
            glm::vec3 screenShake = rotation * controllableEntity.shakeOffset;
            gameapi -> setGameObjectPosition(thirdPersonCamera.value(), playerPos + screenShake, true, Hint { .hint = "[gamelogic] onMovementFrame1" });
            gameapi -> setGameObjectRot(thirdPersonCamera.value(), rotation, true, Hint { .hint = "[gamelogic] onMovementFrame2 rot" });     
          } 
        }else{
          modassert(false, "no third person camaera uhhhh");
        }
      }
    }

  };

  binding.onKeyCallback = [](int32_t id, void* data, int rawKey, int rawScancode, int rawAction, int rawMods) -> void {
    auto keycallback = remapDeviceKeys(rawKey, rawScancode, rawAction, rawMods);
    onKeyCallback(id, data, keycallback.key, keycallback.scancode, keycallback.action, keycallback.mods, keycallback.playerPort);
  };

  binding.onController = [](int32_t id, void* data, int joystick, bool connected){
    modlog("controller connection event", std::to_string(joystick) + " - " + (connected ? "connected" : "disconnected"));
    std::cout << "controller onController debug" << std::endl;
    if (connected){
    }
  };

  binding.onControllerKey = [](int32_t id, void* data, int joystick, BUTTON_TYPE button, bool keyDown){
    modlog("controller key", std::to_string(joystick) + ", key = " + print(button) + ", keydown = " + (keyDown ? "true" : "false"));

    auto keycallbackOpt = remapControllerToKeys(joystick, button, keyDown);
    if (keycallbackOpt.has_value()){
      auto keycallback = keycallbackOpt.value();
      onKeyCallback(id, data, keycallback.key, keycallback.scancode, keycallback.action, keycallback.mods, keycallback.playerPort);
    }
  };

  binding.onMessage = [](int32_t id, void* data, std::string& key, std::any& value){
    if (key == "selected"){
      auto gameObjId = anycast<objid>(value); 
      modassert(gameObjId, "selected value invalid");
      if (!gameapi -> getGameObjNameForId(*gameObjId).has_value()){
        return;
      }
      handleDialogInteract(*gameObjId);
      return;
    }

    if (key == "alert"){
      auto strValue = anycast<std::string>(value); 
      if (strValue != NULL){
        pushAlertMessage(*strValue);
        return;
      }

      auto charStrValue = anycast<const char*>(value);
      if (charStrValue != NULL){
        pushAlertMessage(*charStrValue);
        return;
      }
      modassert(false, "send alert invalid value");
    }

    if (key == "spawn"){
      auto attrValue = anycast<AttributeValue>(value); 
      modassert(attrValue, "spawn value invalid");
      auto strValue = std::get_if<std::string>(attrValue);
      modassert(strValue, "spawn not string value");
      spawnFromAllSpawnpoints(director.managedSpawnpoints, strValue -> c_str());
    }

    if (key == "terminal" && !isShowingTerminal()){
      playMixedSound(getSymbol("screens/terminal"), std::nullopt);
      showTerminal("test");
    }

    if (key == "link"){
      auto attrValue = anycast<MessageWithId>(value); 
      modassert(attrValue, "link message invalid");
      auto linkToValue = getSingleAttr(attrValue -> id, "link");
      modassert(linkToValue.has_value(), "link id does not have a link tag");
      goToLink(linkToValue.value());
    }

    if (key == "ammo"){
      auto itemAcquiredMessage = anycast<ItemAcquiredMessage>(value);
      modassert(itemAcquiredMessage != NULL, "ammo message not an ItemAcquiredMessage");
      deliverEntityAmmo(itemAcquiredMessage -> targetId, itemAcquiredMessage -> amount);
    }

    if (key == "arcade"){
      auto attrValue = anycast<MessageWithId>(value); 
      modassert(attrValue, "message invalid arcade");

      setEntityFocusArcade(attrValue -> id, attrValue -> playerId.value());
    }

    gametypesOnMessage(gametypeSystem, key, value);
    onAiOnMessage(aiData, key, value);

    onTagsMessage(key, value);

    onDebugMessage(key, value);
  };

  binding.onCollisionEnter = [](objid id, void* data, int32_t obj1, int32_t obj2, glm::vec3 pos, glm::vec3 normal, glm::vec3 oppositeNormal, float force) -> void {
    auto gameobj1Exists = gameapi -> gameobjExists(obj1); // this check shouldn't be necessary, is bug
    auto gameobj2Exists = gameapi -> gameobjExists(obj2);
    modassert(gameobj1Exists && gameobj2Exists, "collision enter: objs do not exist");

    auto direction = orientationFromPos(glm::vec3(0.f, 0.f, 0.f), normal) * glm::vec3(0.f, 0.f, -10.f);
    drawDebugRaycast(pos, pos + direction, -1);

    handleCollision(obj1, obj2, "switch-enter", "switch-enter-key", "enter");
    handleCollisionDamage(obj1, obj2);
    handleKillplaneCollision(obj1, obj2);
    handleMomentumCollision(obj1, obj2, pos, normal, force);
    handleCollisionBouncepad(obj1, obj2, normal);
    handleInventoryOnCollision(obj1, obj2);
    handleSpawnCollision(director, obj1, obj2);

    onModeCollision(sceneManagement.managedScene.value().gameMode, obj1, obj2);

    handleCollisionTeleport(obj1, obj2);
    handleGemCollision(obj1, obj2);
    
    handleTriggerZone(obj1, obj2);
    handleOnTriggerEnter(obj1, obj2);

    handleSurfaceCollision(obj1, obj2);
    handleActivationCollision(obj1, obj2);
    handleBreakableCollision(obj1, obj2);

    onCollisionEnterWater(water, obj1, obj2);
    onCollisionEnterSound(gameapi -> rootSceneId(), obj1, obj2, pos);
  };

  binding.onCollisionExit = [](objid id, void* data, int32_t obj1, int32_t obj2) -> void {
    auto gameobj1Exists = gameapi -> gameobjExists(obj1);
    auto gameobj2Exists = gameapi -> gameobjExists(obj2);
    modassert(gameobj1Exists && gameobj2Exists, "collision exit: objs do not exist");
    handleCollision(obj1, obj2, "switch-exit", "switch-exit-key", "exit");
    handleRemoveKillplaneCollision(obj1, obj2);
    onCollisionExitWater(water, obj1, obj2);
    removeSurfaceModifier(obj1, obj2);
    handleOnTriggerExit(obj1, obj2);
  };

  binding.onMouseMoveCallback = [](objid id, void* data, double rawXPos, double rawYPos, float rawXNdc, float rawYNdc) -> void { 
    //modlog("input", std::string("mouse move: ") + print(glm::vec2(xPos, yPos)));
    //modlog("input",  std::string("(xNdc, yNdc)") + print(glm::vec2(xNdc, yNdc)));

    auto mouseMoveCallback = remapMouseMovement(rawXPos, rawYPos, rawXNdc, rawYNdc);
    onMouseMoveCallback(id, data, mouseMoveCallback.xPos, mouseMoveCallback.yPos, mouseMoveCallback.xNdc, mouseMoveCallback.yNdc, mouseMoveCallback.playerPort);
  };

  binding.onMouseCallback = [](objid id, void* data, int rawButton, int rawAction, int rawMods) -> void {
    std::cout << "controller mouse rawButton: " << rawButton << ", action = " << rawAction << std::endl;
    auto mouseCallback = remapMouseCallback(rawButton, rawAction, rawMods);
    onMouseCallback(id, data, mouseCallback.button, mouseCallback.action, mouseCallback.mods, mouseCallback.playerPort);
  };

  binding.onScrollCallback = [](objid id, void* data, double rawAmount) -> void {
    auto scrollCallback = remapScrollCallback(rawAmount);

    onInGameUiScrollCallback(inGameUi, scrollCallback.amount);
    onMovementScrollCallback(movement, scrollCallback.amount, scrollCallback.playerPort);
  };

  binding.onObjectAdded = [](int32_t _, void* data, int32_t idAdded) -> void {
    modlog("objchange onObjectAdded", gameapi -> getGameObjNameForId(idAdded).value());

    onAddEntity(idAdded);
    handleOnAddedTags(idAdded);

    onObjAdded(aiData, idAdded);
  };

  binding.onObjectRemoved = [](int32_t _, void* data, int32_t idRemoved) -> void {
    modlog("objchange onObjectRemoved", gameapi -> getGameObjNameForId(idRemoved).value());
    objectRemoved(idRemoved);
  };

  return binding;
}

std::vector<CScriptBinding> getUserBindings(CustomApiBindings& api){
  std::vector<CScriptBinding> bindings;
  gameapi = &api;
  bindings.push_back(afterworldMainBinding(api, "native/main"));
  return bindings;
} 

bool validateAdditionalResource(ResourceDefinition resource){
  std::string resourcePath = resource.path;
  std::string validationType = resource.validationType;

  std::cout << "custom validator: " << resourcePath << ", type = " << validationType << std::endl;
  if (validationType == "mixedSoundType"){
    return validateMixedSound(resourcePath);
  }
  if (validationType == "songType"){
    return validateSong(resourcePath, resource.isDirectory);
  }
  if (validationType == "materialType"){
    return validateMaterials(resourcePath, resource.isDirectory);
  }
  if (validationType == "weaponType"){
    return validateWeapons(resourcePath, resource.isDirectory);
  }
  if (validationType == "particleType"){
    return validateParticles(resourcePath, resource.isDirectory);
  }
  if (validationType == "playlistType"){
    return validatePlaylists(resourcePath, resource.isDirectory);
  }
  if (validationType == "traitType"){
    return validateTraits(resourcePath, resource.isDirectory);
  }

  return false;
}

AdditionalResourceValidation getAdditionalPathsToValidate(){
  return AdditionalResourceValidation {
    .additionalPaths = paths::allFileResources,
    .additionalDirectories = paths::allDirectoryResources,
    .additionalAttributes = { "destroy", "config" },
    .additionalResources = paths::allResourceDefinitions,
    .additionalResourceValidator = validateAdditionalResource,
  };
}

void setupGameCompileFn(std::unordered_map<std::string, std::string>& args){
  auto ballgameCompile = getCompileMapForBallGame();
  setCompileFn(ballgameCompile);
}


AdditionalVmSysCalls getAdditionalVmSysCalls(){
  return AdditionalVmSysCalls {
    .header = "../afterworld/data/cvm/afterworld.h",
    .dispatchVmSyscalls = afterworldDispatchVmSyscalls,
  };
}
