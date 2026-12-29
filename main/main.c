#include "lights.h"
#include "motors.h"
#include "sound.h"
#include "web.h"
#include "wifi_ap.h"

void app_main(void)
{
    motors_init(); /* first, so the motor pins are driven low as early as possible */
    lights_init();
    sound_init();
    wifi_ap_start();
    web_start();
}
