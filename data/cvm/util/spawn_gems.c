#include <afterworld.h>


int main(void){

	mod_optional_int inventory;
	inventory.present = 0;
	inventory.value = 0;

	game_getInventoryByName(&inventory, "progression");
	if (!inventory.present){
		mod_optional_int owner;
		owner.present = 0;
		owner.value = 0;
		game_createInventory(&inventory, owner, "progression");
	}
	if (!inventory.present){
		modprint("inventory spawn:  Could not find or create progression inventory\n");
		return -1;
	}

	modprint("inventory spawn: found inventory progression\n");



	//game_createInventory(mod_optional_int *result, 0, 0);



	while(1){
		mod_yield();
	}
	return;
}