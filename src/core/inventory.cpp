#include "./inventory.h"

extern CustomApiBindings* gameapi;

extern std::unordered_map<objid, Inventory> scopenameToInventory;     // static-state extern

static std::unordered_map<objid, objid> entityInventories;
static std::unordered_map<std::string, objid> namedInventories;
static std::int64_t nextInventoryId = 1;

const int INFINITE_ITEM_COUNT = 9999;
objid addInventory(std::optional<objid> owner, std::optional<std::string> name){
  if (owner.has_value()){
    auto existing = entityInventories.find(owner.value());
    if (existing != entityInventories.end()){
      modassert(false, "inventory already exists for entity");
      return existing->second;
    }
  }
  if (name.has_value()){
    auto existing = namedInventories.find(name.value());
    if (existing != namedInventories.end()){
      modassert(false, "inventory already exists for name");
      return existing->second;
    }
  }
  objid id = static_cast<objid>(nextInventoryId++);
  modlog("add inventory added id:", std::to_string(id));
  scopenameToInventory.emplace(id, Inventory {
      .infinite = true,
      .items = {
        { "gold",  100 },
        { "pistol",  10 },
        { "fork",  100 },
        { "pistol-ammo", 10 },
        { "fork-ammo", 50 },
        { "autogun", 1 },
        { "autogun-ammo", 100 },
        { "electrogun",  100 },
        { "electrogun-ammo", 10000 },
        { "railgun",  1 },
        { "railgun-ammo", 10 },
        { "eyegun",  1 },
        { "eyegun-ammo", 20 },
        { "sniper",  1 },
        { "sniper-ammo", 10 },
      },
      .owner = owner,
      .name = name,
    });
  if (owner.has_value()){
    entityInventories.emplace(owner.value(), id);
  }
  if (name.has_value()){
    namedInventories.emplace(name.value(), id);
  }
  return id;
}

objid addInventory(const std::string& name){
  return addInventory(std::nullopt, name);
}

std::optional<objid> inventoryForEntity(objid entity){
  auto found = entityInventories.find(entity);
  if (found == entityInventories.end()){
    return std::nullopt;
  }
  return found->second;
}

std::optional<objid> inventoryForName(const std::string& name){
  auto found = namedInventories.find(name);
  if (found == namedInventories.end()){
    return std::nullopt;
  }
  return found->second;
}

bool inventoryExists(objid inventory){
  return scopenameToInventory.find(inventory) != scopenameToInventory.end();
}

void removeInventory(objid id){
  auto found = scopenameToInventory.find(id);
  if (found != scopenameToInventory.end()){
    modlog("remove inventory added id:", std::to_string(id));
    if (found->second.owner.has_value()){
      entityInventories.erase(found->second.owner.value());
    }
    if (found->second.name.has_value()){
      namedInventories.erase(found->second.name.value());
    }
    scopenameToInventory.erase(found);
  }
}

void setInventoryInfinite(objid inventory, bool infinite){
  modassert(scopenameToInventory.find(inventory) != scopenameToInventory.end(), std::string("setInventoryInfinite inventory does not exist: ") + std::to_string(inventory));
  scopenameToInventory.at(inventory).infinite = infinite;
}


int currentItemCount(objid inventory, std::string name){
  modassert(scopenameToInventory.find(inventory) != scopenameToInventory.end(), "currentItemCount inventory does not exist");
  Inventory& inven = scopenameToInventory.at(inventory);
  if (inven.infinite){
    return INFINITE_ITEM_COUNT;
  }
  return inven.items.at(name);
}

void updateItemCount(objid inventory, std::string name, int count){
  modassert(scopenameToInventory.find(inventory) != scopenameToInventory.end(), "updateItemCount inventory does not exist");
  scopenameToInventory.at(inventory).items[name] = count;
}

std::optional<int> tryCurrentItemCount(objid inventory, const std::string& name){
  auto found = scopenameToInventory.find(inventory);
  if (found == scopenameToInventory.end()){
    return std::nullopt;
  }
  if (found->second.infinite){
    return INFINITE_ITEM_COUNT;
  }
  auto item = found->second.items.find(name);
  if (item == found->second.items.end()){
    return std::nullopt;
  }
  return item->second;
}

bool tryUpdateItemCount(objid inventory, const std::string& name, int count){
  auto found = scopenameToInventory.find(inventory);
  if (found == scopenameToInventory.end()){
    return false;
  }
  found->second.items[name] = count;
  return true;
}


///////////////////
// Gun logic

bool hasGun(objid inventory, std::string& gun){
  modassert(scopenameToInventory.find(inventory) != scopenameToInventory.end(), "hasGun inventory does not exist");
  Inventory& inven = scopenameToInventory.at(inventory);
  if (inven.infinite){
    return true;
  }
  return inven.items.find(gun) != inven.items.end();
}

std::string ammoNameForGun(std::string& gun){
  return gun + "-ammo";
}
int ammoForGun(objid inventory, std::string& gun){
  std::cout << "gun is: " << gun << std::endl;
  std::string ammoName = ammoNameForGun(gun);
  modassert(scopenameToInventory.find(inventory) != scopenameToInventory.end(), std::string("ammoForGun inventory does not exist: ") + std::to_string(inventory));

  Inventory& inven = scopenameToInventory.at(inventory);
  if (inven.infinite){
    return INFINITE_ITEM_COUNT;
  }
  return inven.items.at(ammoName);
}

void setGunAmmo(objid inventory, std::string gun, int currentAmmo){
  updateItemCount(inventory, ammoNameForGun(gun), currentAmmo);
}


bool isPlayer(objid id){
  auto playerAttr = getSingleAttr(id, "player");
  return playerAttr.has_value() && playerAttr.value() == "default";
}
bool isPickup(objid id){
  auto playerAttr = getSingleAttr(id, "pickup");
  return playerAttr.has_value();
}
void tryPickupItem(objid gameObjId, objid playerId){
  auto inventory = inventoryForEntity(playerId);
  if (!inventory.has_value()){
    return;
  }

  auto objAttr = getAttrHandle(gameObjId);
  auto pickup = getStrAttr(objAttr, "pickup");
  if (pickup.has_value()){
    auto pickupTrigger = getStrAttr(objAttr, "pickup-trigger");
    auto pickupQuantity = getFloatAttr(objAttr, "pickup-amount");
    auto pickupType = getStrAttr(objAttr, "pickup-type");
    auto pickupRemove = getStrAttr(objAttr, "pickup-remove");
    auto quantityAmount = pickupQuantity.has_value() ? pickupQuantity.value() : 1.f;

    auto oldItemCount = currentItemCount(inventory.value(), pickup.value());
    int newItemCount = static_cast<int>((pickupType.has_value() && pickupType.value() == "replace") ? quantityAmount : (oldItemCount + quantityAmount));
    updateItemCount(inventory.value(), pickup.value(), newItemCount);

    if (!pickupRemove.has_value()){
      gameapi -> removeByGroupId(gameObjId);
    }else if (pickupRemove.value() == "prefab"){
      auto prefabRootId = gameapi -> prefabId(gameObjId);
      modassert(prefabRootId.has_value(), "inventory remove prefab, but object id is not a prefab type");
      gameapi -> removeByGroupId(prefabRootId.value());
    }
    
    if (pickupTrigger.has_value()){
      ItemAcquiredMessage itemAcquiredMessage {
        .targetId = playerId,
        .itemId = gameObjId,
        .amount = newItemCount,
      };
      gameapi -> sendNotifyMessage(pickupTrigger.value(), itemAcquiredMessage);
    }
  }
}
void handleInventoryOnCollision(int32_t obj1, int32_t obj2){
  modlog("handleInventoryOnCollision: ", gameapi -> getGameObjNameForId(obj1).value() + ", " + gameapi -> getGameObjNameForId(obj2).value());

  auto obj1IsPlayer = isPlayer(obj1);
  auto obj2IsPlayer = isPlayer(obj2);
  auto obj1IsPickup = isPickup(obj1);
  auto obj2IsPickup = isPickup(obj2);

  std::cout << "handleInventoryOnCollision obj1IsPlayer = " << obj1IsPlayer << ", obj2IsPlayer = " << obj2IsPlayer << std::endl;
  std::cout << "handleInventoryOnCollision obj1IsPickup = " << obj1IsPickup << ", obj2IsPickup = " << obj2IsPickup << std::endl;

  if (obj1IsPlayer && obj2IsPickup){
    tryPickupItem(obj2, obj1);
  }else if (obj2IsPlayer && obj1IsPickup){
    tryPickupItem(obj1, obj2);
  }
}