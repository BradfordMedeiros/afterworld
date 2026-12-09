#include "./vm_scripting.h"

#include "./bindings.h"
#include "./controls.h"
#include "./interaction/gizmo.h"
#include "./resources/sound.h"
#include "./tags.h"
#include "../../ModEngine/src/common/symbols.h"

#include <stdexcept>

std::string currentGameMode() {
  auto gameMode = getManagedSceneGameMode();
  if (!gameMode.has_value()) return "none";
  return modeTypeString(gameMode.value());
}


std::uint64_t afterworldDispatchVmSyscalls(
    modengine::cvm::RiscvVm& guest, std::uint32_t id,
    const std::array<std::uint64_t, 6>& arguments) {
  switch (id) {
  case 0x1000:
    return modengine::cvm::detail::writeResult(guest, currentGameMode(), arguments[5]);
  case 0x1001:
    return modengine::cvm::detail::writeResult(
        guest, static_cast<std::int32_t>(getDefaultPlayerIndex()), arguments[5]);
  case 0x1002: {
    auto playerIndex = modengine::cvm::detail::readInt32(arguments[0]);
    auto entityId = getEntityForPlayerIndex(playerIndex);
    std::cout << "vm: playerIndex: " << playerIndex << ", entityId = " << print(entityId) << std::endl;
    return modengine::cvm::detail::writeResult(guest, entityId, arguments[5]);    
  }

  case 0x1003: {
    if (arguments[0] > 1) throw std::runtime_error("invalid optional camera flag");
    std::optional<objid> camera;
    if (arguments[0]) camera = modengine::cvm::detail::readInt32(arguments[1]);
    setTempCamera(camera, modengine::cvm::detail::readInt32(arguments[2]));
    return 0;
  }
  case 0x1004:
    return modengine::cvm::detail::writeResult(
        guest,
        getEntityPositionByPlayerIndex(modengine::cvm::detail::readInt32(arguments[0])),
        arguments[5]);
  case 0x1005: {
    auto entityId = modengine::cvm::detail::readInt32(arguments[0]);
    auto vec3Value = modengine::cvm::detail::readVec3(guest, arguments[1]);
    std::cout << "apply impulse vm: " << entityId << ", " << print(vec3Value) << std::endl;
    applyImpulseAffectMovement(entityId, vec3Value);
    return 0;
  }
  case 0x1006: {
    auto gun = modengine::cvm::detail::readString(guest, arguments[0]);
    maybeChangeGunUpdateUi(gun.c_str());
    return 0;
  }
  case 0x1007: {
    const auto levels = allLevelNames();
    std::string names;
    for (const auto& level : levels) {
      if (!names.empty()) names.push_back('\n');
      names += level;
    }
    return modengine::cvm::detail::writeResult(guest, names, arguments[5]);
  }
  case 0x1008:
    goToLevel(modengine::cvm::detail::readString(guest, arguments[0]));
    return 0;
  case 0x1009:
    return modengine::cvm::detail::writeResult(
        guest, getGlobalState().control.lookAtId, arguments[5]);
  case 0x100a: {
    auto name = modengine::cvm::detail::readString(guest, arguments[0]);
    std::optional<glm::vec3> position;
    if (arguments[1]){
      position = modengine::cvm::detail::readVec3(guest, arguments[1]);
    }
    playMixedSound(getSymbol(name), position);
    return 0;
  }
  case 0x100b:
    return modengine::cvm::detail::writeResult(guest, vmScriptOwner(guest.scriptId), arguments[5]);
  default:
    throw std::runtime_error("afterworldDispatchVmSyscalls unknown engine API function");
  }
}
