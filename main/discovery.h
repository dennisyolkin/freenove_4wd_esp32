#pragma once

#include "esp_err.h"

/*
 * Network discovery via mDNS (multicast DNS): announces the car on the local
 * network so it is reachable as <hostname>.local without knowing its IP address.
 */

/** Start the mDNS responder and announce `hostname`.local. */
esp_err_t discovery_start(const char *hostname);
