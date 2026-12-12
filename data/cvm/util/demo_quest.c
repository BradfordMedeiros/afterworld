#include <afterworld.h>
#include <modengine_util.h>

int main(void) {

	modprint("demo quest: started\n");

	const char* values[] = {
		"one",
		"two",
		"three"
	};	
	int numStrings = 3;

	mod_waitForEvent("testbuttonevent");
	modprint("button door was opened\n");

	while(1){

		for (int i = 0; i < numStrings; i++){
			mod_alert(values[i]);
			mod_waitForSeconds(1, 1);
		}



	}
	return 0;
}