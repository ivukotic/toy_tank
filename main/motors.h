#pragma once

void motors_init(void);

/* Track power, -100 (full reverse) to 100 (full forward). Must be called again
 * within CONFIG_TANK_FAILSAFE_MS or the motors stop. */
void motors_set(int left, int right);

/* Current power of the faster track, 0 to 100. */
int motors_load(void);
