/*
 * Shapes of the JSON returned by the firmware's HTTP API.
 * Keep in sync with the C handlers in main/api_*.c.
 */

/**
 * Wi-Fi state is a *discriminated union*: the `connected` field tells TypeScript
 * which variant we have, so `ssid`/`rssi`/`ip` can only be read after checking it.
 */
export type WifiStatus =
  { connected: false } | { connected: true; ssid: string; rssi: number; ip: string }

/** GET /api/status */
export interface Status {
  uptime_s: number
  heap: {
    free: number
    min_free: number
  }
  wifi: WifiStatus
  firmware: {
    version: string
    idf: string
    partition: string
  }
  reset_reason: string
}
