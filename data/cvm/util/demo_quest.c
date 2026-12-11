#include <afterworld.h>
#include <modengine_util.h>

int main(void) {
	double time = mod_timeSeconds(1);

	int counter = 0;
	while(1){
		double currentTime = mod_timeSeconds(1);
		if (currentTime - time > 2){
			time = currentTime;
			modprint("demo quest\n");

			counter++;
			char buffer[64];

			float someValue = 123.4;
			snprintf(buffer, sizeof(buffer), "alert: %i, value = %f", counter, time);

			modprint("format is: %s", buffer);

			//mod_alert(buffer);
		}

	}
	return 0;
}