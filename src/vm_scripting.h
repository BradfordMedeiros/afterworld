#ifndef AFTERWORLD_VM_SCRIPTING_H
#define AFTERWORLD_VM_SCRIPTING_H

#include "../../ModEngine/src/cvm/riscv_vm.h"

std::string currentGameMode();

std::uint64_t afterworldDispatchVmSyscalls(
    modengine::cvm::RiscvVm& guest, std::uint32_t id,
    const std::array<std::uint64_t, 6>& arguments);

#endif
