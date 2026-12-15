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
  float tint[4];
  std::uint32_t shaderPresent;
  std::uint32_t shaderId;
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
    float opacity = 1.f;
    glm::vec4 tint(1.f, 1.f, 1.f, 1.f);
    std::optional<ShapeOptions> shapeOptions;
    if (arguments[5]){
      VmTextureRectOptions options{};
      if (!modengine::cvm::readMemory(
          guest, modengine::cvm::detail::guestAddress(arguments[5]),
          reinterpret_cast<std::uint8_t*>(&options), sizeof(options))){
        throw std::runtime_error("invalid VM texture rectangle options pointer");
      }

      opacity = vmFloat(options.opacityBits);
      if (!std::isfinite(opacity) || opacity < 0.f || opacity > 1.f){
        throw std::runtime_error("invalid VM texture rectangle opacity");
      }
      if (options.textureAddress){
        texture = modengine::cvm::detail::readString(guest, options.textureAddress);
      }
      for (const float channel : options.tint) {
        if (!std::isfinite(channel) || channel < 0.f || channel > 1.f) {
          throw std::runtime_error("invalid VM texture rectangle tint");
        }
      }
      tint = glm::vec4(
          options.tint[0], options.tint[1], options.tint[2], options.tint[3]);
      if (options.shaderPresent > 1) {
        throw std::runtime_error("invalid VM texture rectangle shader option");
      }
      if (options.shaderPresent) {
        shapeOptions = ShapeOptions{.shaderId = options.shaderId};
      }
    }

    gameapi -> drawRect(
        centerX, centerY, width, height, false,
        glm::vec4(tint.r, tint.g, tint.b, tint.a * opacity), textureId, true,
        std::nullopt, texture, shapeOptions);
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
  case 0x1010: {
    const auto text = modengine::cvm::detail::readString(guest, arguments[0]);
    const auto textureId = static_cast<unsigned int>(arguments[1]);
    const auto left = vmFloat(arguments[2]);
    const auto top = vmFloat(arguments[3]);
    const auto fontSize = static_cast<unsigned int>(arguments[4]);
    if (!std::isfinite(left) || !std::isfinite(top) || fontSize == 0){
      throw std::runtime_error("invalid VM texture text options");
    }
    std::optional<glm::vec4> tint;
    if (arguments[5]){
      struct VmTextureTextTint {
        float r;
        float g;
        float b;
        float a;
      } tintValue{};
      if (!modengine::cvm::readMemory(
          guest, modengine::cvm::detail::guestAddress(arguments[5]),
          reinterpret_cast<std::uint8_t*>(&tintValue), sizeof(tintValue))){
        throw std::runtime_error("invalid VM texture text tint pointer");
      }
      if (!std::isfinite(tintValue.r) || !std::isfinite(tintValue.g) ||
          !std::isfinite(tintValue.b) || !std::isfinite(tintValue.a) ||
          tintValue.r < 0.f || tintValue.r > 1.f ||
          tintValue.g < 0.f || tintValue.g > 1.f ||
          tintValue.b < 0.f || tintValue.b > 1.f ||
          tintValue.a < 0.f || tintValue.a > 1.f){
        throw std::runtime_error("invalid VM texture text tint");
      }
      tint = glm::vec4(tintValue.r, tintValue.g, tintValue.b, tintValue.a);
    }
    gameapi -> drawText(
        text, left, top, fontSize, false, tint, textureId, false,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt);
    return 0;
  }
  case 0x1011: {
    const auto objectId = modengine::cvm::detail::readInt32(arguments[0]);
    const auto suffix = modengine::cvm::detail::readString(guest, arguments[1]);
    return modengine::cvm::detail::writeResult(
        guest, findChildObjBySuffix(objectId, suffix.c_str()), arguments[5]);
  }
  case 0x1012: {
    const auto name = modengine::cvm::detail::readString(guest, arguments[0]);
    const auto directory =
        modengine::cvm::detail::readString(guest, arguments[1]);
    const auto shader = gameapi->loadShader(name, directory);
    if (shader == nullptr) {
      return 0;
    }
    return modengine::cvm::detail::writeResult(
        guest, std::optional<unsigned int>(*shader), arguments[5]);
  }
  case 0x1013: {
    if (arguments[0] > 1) return 0;
    std::optional<objid> owner;
    if (arguments[0]){
      owner = modengine::cvm::detail::readInt32(arguments[1]);
      if (!gameapi->gameobjExists(owner.value()) || inventoryForEntity(owner.value()).has_value()){
        return 0;
      }
    }
    std::optional<std::string> name;
    if (arguments[2]){
      name = modengine::cvm::detail::readString(guest, arguments[2]);
      if (inventoryForName(name.value()).has_value()){
        return 0;
      }
    }
    return modengine::cvm::detail::writeResult(
        guest, std::optional<objid>(addInventory(owner, name)), arguments[5]);
  }
  case 0x1014: {
    const auto inventory = modengine::cvm::detail::readInt32(arguments[0]);
    if (!inventoryExists(inventory)) return 0;
    removeInventory(inventory);
    return 1;
  }
  case 0x1015:
    return modengine::cvm::detail::writeResult(
        guest, inventoryForName(modengine::cvm::detail::readString(guest, arguments[0])), arguments[5]);
  case 0x1016:
    return modengine::cvm::detail::writeResult(
        guest, inventoryForEntity(modengine::cvm::detail::readInt32(arguments[0])), arguments[5]);
  case 0x1017: {
    const auto inventory = modengine::cvm::detail::readInt32(arguments[0]);
    const auto item = modengine::cvm::detail::readString(guest, arguments[1]);
    return modengine::cvm::detail::writeResult(
        guest, tryCurrentItemCount(inventory, item), arguments[5]);
  }
  case 0x1018: {
    const auto inventory = modengine::cvm::detail::readInt32(arguments[0]);
    const auto item = modengine::cvm::detail::readString(guest, arguments[1]);
    const auto count = modengine::cvm::detail::readInt32(arguments[2]);
    return tryUpdateItemCount(inventory, item, count) ? 1 : 0;
  }
  case 0x1019: {
    const auto name = modengine::cvm::detail::readString(guest, arguments[0]);
    const auto status = arguments[1];
    QuestStatus questStatus;
    switch (status) {
    case 0:
      questStatus = QUEST_INACTIVE;
      break;
    case 1:
      questStatus = QUEST_ACTIVE;
      break;
    case 2:
      questStatus = QUEST_COMPLETED;
      break;
    case 3:
      questStatus = QUEST_FAILED;
      break;
    default:
      throw std::runtime_error("invalid quest status");
    }
    return setQuestStatus(name, questStatus);
  }
  default:
    throw std::runtime_error("afterworldDispatchVmSyscalls unknown engine API function");
  }
}
