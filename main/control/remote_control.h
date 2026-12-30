#pragma once

#include "esp_err.h"

/*
 * Controls the car with the kit's IR remote, also without Wi-Fi:
 *
 *   + -  prev next     drive forward / backward, turn left / right on the spot
 *   2 8  4 6           head up / down, left / right
 *   5                  centre the head
 *   C                  horn
 *
 * Everything lasts as long as the key is held. The remote then repeats its signal every ~108 ms;
 * without it the car stops by itself, for example when it can't see the remote any more.
 */

/** Start reacting to keys. Call after the hardware is initialised; missing devices are skipped. */
void remote_control_start(void);
