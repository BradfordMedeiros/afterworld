#include "./vm_scripting.h"

#include "./bindings.h"
#include "./controls.h"
#include "./interaction/gizmo.h"
#include "./resources/sound.h"
#include "./tags.h"
#include "../../ModEngine/src/common/symbols.h"

#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

extern CustomApiBindings* gameapi;


struct VmTextureHit {
  std::int32_t present;
  std::int32_t objectId;
  float u;
  float v;
};

struct VmTextureRectOptions {
  std::uint64_t textureAddress;
  std::uint32_t opacityBits;
  std::uint32_t reserved;
};

static float vmFloat(std::uint64_t word) {
  const auto bits = static_cast<std::uint32_t>(word);
  float value;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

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
  case 0x100c: {
    const auto owner = vmScriptOwner(guest.scriptId);
    if (!owner.has_value()) {
      throw std::runtime_error("VM texture creation requires an owning game object");
    }

    const auto width = arguments[1];
    const auto height = arguments[2];
    if (width == 0 || height == 0 ||
        width > std::numeric_limits<unsigned int>::max() ||
        height > std::numeric_limits<unsigned int>::max()) {
      throw std::runtime_error("invalid VM texture dimensions");
    }

    const auto name = modengine::cvm::detail::readString(guest, arguments[0]);
    const auto textureId = gameapi -> createTexture(
        name, static_cast<unsigned int>(width),
        static_cast<unsigned int>(height), owner.value());
    return modengine::cvm::detail::writeResult(guest, textureId, arguments[5]);
  }
  case 0x100d: {
    const auto textureId = static_cast<unsigned int>(arguments[0]);
    const auto centerX = vmFloat(arguments[1]);
    const auto centerY = vmFloat(arguments[2]);
    const auto width = vmFloat(arguments[3]);
    const auto height = vmFloat(arguments[4]);
    if (!std::isfinite(centerX) || !std::isfinite(centerY) ||
        !std::isfinite(width) || !std::isfinite(height) ||
        width <= 0.f || height <= 0.f) {
      throw std::runtime_error("invalid VM texture rectangle");
    }

    std::optional<std::string> texture;
    if (arguments[5]) {
      texture = modengine::cvm::detail::readString(guest, arguments[5]);
    }

    gameapi -> drawRect(
        centerX, centerY, width, height, false,
        glm::vec4(1.f, 1.f, 1.f, 1.f), textureId, true,
        std::nullopt, texture, std::nullopt);
    return 0;
  }
  case 0x100e: {
    const auto lookAt = getGlobalState().control.lookAtId;
    const auto uv = getGlobalState().control.texCoordUvView;
    const VmTextureHit result {
        lookAt.has_value() ? 1 : 0,
        lookAt.value_or(-1),
        uv.x,
        uv.y,
    };
    if (!modengine::cvm::writeMemory(
            guest, modengine::cvm::detail::guestAddress(arguments[0]),
            reinterpret_cast<const std::uint8_t*>(&result), sizeof(result))) {
      throw std::runtime_error("invalid VM texture-hit result pointer");
    }
    return 0;
  }
  case 0x100f: {
    const auto textureId = static_cast<unsigned int>(arguments[0]);
    const auto centerX = vmFloat(arguments[1]);
    const auto centerY = vmFloat(arguments[2]);
    const auto width = vmFloat(arguments[3]);
    const auto height = vmFloat(arguments[4]);
    if (!std::isfinite(centerX) || !std::isfinite(centerY) ||
        !std::isfinite(width) || !std::isfinite(height) ||
        width <= 0.f || height <= 0.f) {
      throw std::runtime_error("invalid VM texture rectangle");
    }

    VmTextureRectOptions options{};
    if (!modengine::cvm::readMemory(
            guest, modengine::cvm::detail::guestAddress(arguments[5]),
            reinterpret_cast<std::uint8_t*>(&options), sizeof(options))) {
      throw std::runtime_error("invalid VM texture rectangle options pointer");
    }

    const auto opacity = vmFloat(options.opacityBits);
    if (!std::isfinite(opacity) || opacity < 0.f || opacity > 1.f) {
      throw std::runtime_error("invalid VM texture rectangle opacity");
    }

    std::optional<std::string> texture;
    if (options.textureAddress) {
      texture = modengine::cvm::detail::readString(guest, options.textureAddress);
    }

    gameapi -> drawRect(
        centerX, centerY, width, height, false,
        glm::vec4(1.f, 1.f, 1.f, opacity), textureId, true,
        std::nullopt, texture, std::nullopt);
    return 0;
  }
  default:
    throw std::runtime_error("afterworldDispatchVmSyscalls unknown engine API function");
  }
}
