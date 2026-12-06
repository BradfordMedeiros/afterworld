#include "./vm_scripting.h"

#include "./bindings.h"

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
  case 0x1002:
    return modengine::cvm::detail::writeResult(
        guest, getEntityForPlayerIndex(modengine::cvm::detail::readInt32(arguments[0])),
        arguments[5]);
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
  default:
    throw std::runtime_error("afterworldDispatchVmSyscalls unknown engine API function");
  }
}
