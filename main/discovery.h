#pragma once

#include <stdint.h>
#include "esp_err.h"

/*
 * Network discovery via mDNS (multicast DNS): announces the car on the local
 * network so it is reachable as <hostname>.local without knowing its IP address.
 */

/** Start the mDNS responder and announce `hostname`.local. */
esp_err_t discovery_start(const char *hostname);

/** Advertise an HTTP service (_http._tcp) on `port`, so browsers/scanners can discover the car. */
esp_err_t discovery_advertise_http(uint16_t port);
