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

/** A chip the board is expected to have on the I2C bus. */
export interface I2cDevice {
  address: number // 7-bit address
  chip: string
  role: string
  found: boolean
}

/** GET /api/i2c — live bus scan */
export interface I2cScan {
  devices: I2cDevice[]
  unexpected: number[] // addresses that answered but aren't in `devices`
}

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
