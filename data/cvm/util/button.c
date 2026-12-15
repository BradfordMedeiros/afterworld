

#include <afterworld.h>
#include <modengine_util.h>

int main(void){
  	mod_optional_int owner;
  	game_getScriptOwner(&owner);

	if (!owner.present){
		modprint("button: owner not found\n");
		return 0;
	}


	char buffer[128] = "";
	mod_attribute attr;

	int foundButtonEvent =  0;
	foundButtonEvent = mod_getObjectAttr(owner.value, "buttonevent", &attr, buffer, sizeof(buffer));
	if(!foundButtonEvent){
		modprint("button: attr buttonevent not defined\n");
		return 0;
	}
	if (attr.type != MOD_ATTR_STRING){
		modprint("button: attr is not a string\n");
		return 0;
	}


	modprint("button: owner found\n");

	mod_vec4 tint = { 0.f, 0.f, 1.f, 1.f };
	mod_attribute attribute;
	mod_attr_vec4(&attribute, "tint", &tint);
  	mod_setObjectAttr(owner.value, &attribute);

	while(1){

		int isEPressed = mod_isKeyDown('E');
		if (isEPressed){
		  	mod_texture_hit hit;
  			game_getLookAtTextureHit(&hit);
  			if (hit.present && hit.objectId == owner.value) {
  			  mod_setObjectAttr(owner.value, &attribute);

  			  char printMessageBuffer[128] = "";
			  snprintf(printMessageBuffer, sizeof(printMessageBuffer), "demo quest button pressed: %s\n", buffer);

  			  modprint(printMessageBuffer);
  			  mod_publishEvent(buffer);
  			  return 0;
  			}else{
  				modprint("button pressed, but no hit object\n");
  			}
		}
		mod_yield();
	}
	return 0;

}