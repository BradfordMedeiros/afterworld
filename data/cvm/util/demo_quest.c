#include <afterworld.h>
#include <modengine_util.h>

int main(void) {

	modprint("demo quest: test quest started\n");

	const char* values[] = {
		"one",
		"two",
		"three"
	};	
	int numStrings = 3;


	mod_waitForEvent("testbuttonevent");
	modprint("demo quest: button door was opened\n");

	modprint("demo quest: sleeping script\n");
	mod_sleep_script("testbuttonevent2");

	modprint("demo quest: script woke up\n");


	return 0;
}