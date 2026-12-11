#ifndef MOD_AFTERWORLD_INVENTORY
#define MOD_AFTERWORLD_INVENTORY

#include <iostream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "../../../ModEngine/src/cscript/cscript_binding.h"
#include "../util.h"

struct Inventory {
  bool infinite;
  std::unordered_map<std::string, int> items;
  std::optional<objid> owner;
  std::optional<std::string> name;
};

objid getUnlimitedInventory();
objid getDefaultInventory();

objid inventoryById(objid id);

objid addInventory(std::optional<objid> owner = std::nullopt, std::optional<std::string> name = std::nullopt);
objid addInventory(const std::string& name);
std::optional<objid> inventoryForEntity(objid entity);
std::optional<objid> inventoryForName(const std::string& name);
bool inventoryExists(objid inventory);
void removeInventory(objid inventory);

int currentItemCount(objid inventory, std::string name);
void updateItemCount(objid inventory, std::string name, int count);
std::optional<int> tryCurrentItemCount(objid inventory, const std::string& name);
bool tryUpdateItemCount(objid inventory, const std::string& name, int count);

bool hasGun(objid inventory, std::string& gun);
int ammoForGun(objid inventory, std::string& gun);
void setGunAmmo(objid inventory, std::string gun, int currentAmmo);
void debugPrintInventory();

struct ItemAcquiredMessage {
  objid targetId;
  objid itemId;
  int amount;
};
void handleInventoryOnCollision(int32_t obj1, int32_t obj2);

#endif