/*
 * Shapes of the JSON returned by the firmware's HTTP API.
 * Keep in sync with the C handlers in main/api/api_*.c.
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
  /** May be unplugged: its absence is normal, not a fault. */
  optional: boolean
  found: boolean
}

/** GET /api/i2c — live bus scan */
export interface I2cScan {
  devices: I2cDevice[]
  unexpected: number[] // addresses that answered but aren't in `devices`
}

export type Wheel = 'm1' | 'm2' | 'm3' | 'm4'

/** POST /api/motors body. Speeds are percent -100..100; the motors stop after duration_ms (default 1000, max 5000). */
export type MotorCommand =
  | { left: number; right: number; duration_ms?: number }
  | { wheel: Wheel; speed: number; duration_ms?: number }

/** Response of POST /api/motors and /api/motors/stop: commanded speed of M1..M4. */
export interface MotorsState {
  wheels: [number, number, number, number]
}

/** Speed of each side, percent -100..100. */
export interface WheelSpeeds {
  left: number
  right: number
}

/** Degrees: pan 0 = left, 180 = right, seen from behind the car; a bigger tilt is further up. */
export interface HeadAngles {
  pan: number
  tilt: number
}

/** Message to the WebSocket /api/drive: drive, turn the head, sound the horn, or nothing (`{}`). */
export type DriveCommand = Partial<WheelSpeeds & HeadAngles & { horn: boolean }>

/** What was commanded last, and the distance measured where the head points. */
export interface DriveStatus extends WheelSpeeds, HeadAngles {
  /** null: no echo. Missing while there is no reading, e.g. just after connecting. */
  distance_mm?: number | null
}

/** The car's answer to each message, or why it refused. */
export type DriveAnswer = DriveStatus | { error: string }

export type ServoName = 'pan' | 'tilt'

/** One servo in GET/POST /api/servos. `angle` is the last commanded angle (servos don't report back). */
export interface Servo {
  name: ServoName
  angle: number
  min: number
  max: number
}

/** Response of GET and POST /api/servos. */
export interface ServosState {
  servos: Servo[]
}

/** POST /api/servos body; angle must be within the servo's min..max. */
export interface ServoCommand {
  servo: ServoName
  angle: number
}

/** GET /api/line: true = the sensor sees a dark line (or no surface: car lifted). */
export interface LineSensor {
  left: boolean
  middle: boolean
  right: boolean
}

/**
 * GET/POST /api/matrix: 8 rows (top to bottom) of 16 characters, '.' = off, '#' = on,
 * as seen from in front of the car. In a POST both fields are optional (at least one required).
 */
export interface LedMatrix {
  rows: string[]
  brightness: number
}

/** POST /api/buzzer body: [freq_hz (0 = pause, else 50..10000), duration_ms (10..5000)], max 32 notes / 10 s. */
export type BuzzerNote = [freqHz: number, durationMs: number]

/** Response of POST /api/buzzer and /api/buzzer/stop. */
export interface BuzzerState {
  playing: boolean
}

/** GET /api/distance: null when no echo came back (nothing in range). */
export interface Distance {
  distance_mm: number | null
}

/**
 * The last key press on the IR remote. key is null for codes not in the kit remote's table.
 * repeats: repeat codes since the press (~one per 108 ms held); age_ms: since the last signal.
 */
export interface IrKey {
  address: number
  command: number
  key: string | null
  repeats: number
  age_ms: number
}

/** GET /api/ir: last is null until a key was received. */
export interface IrState {
  last: IrKey | null
  presses: number
}

/** GET /api/light: balance -100..100, negative = brighter on the left, positive = right. */
export interface LightSensor {
  voltage_mv: number
  balance: number
}

/** [red, green, blue], each 0..255 */
export type Rgb = [number, number, number]

/** GET /api/leds: 12 LEDs in chain order; colours before brightness scaling. */
export interface Leds {
  brightness: number
  leds: Rgb[]
}

/** POST /api/leds: color or leds (not both), and/or brightness 0..128. */
export interface LedsCommand {
  color?: Rgb
  leds?: Rgb[]
  brightness?: number
}

/** GET /api/camera. The frame itself is GET /api/camera.jpg (image/jpeg). */
export interface CameraInfo {
  sensor: string
  /** false while stopped to save power; a snapshot or stream starts it (~1.1 s), 30 s idle stops it */
  running: boolean
  /** true while a client receives /api/camera/stream (one at a time) */
  streaming: boolean
  width: number
  height: number
  /** 0..63, lower = better quality and bigger frames */
  jpeg_quality: number
  vflip: boolean
  hmirror: boolean
}

/** One kind of memory, in bytes. */
export interface HeapRegion {
  total: number
  free: number
  /** Lowest `free` since boot */
  min_free: number
  /** Biggest single allocation possible now */
  largest_block: number
}

/** A flash partition that can hold a firmware image; updates alternate between the two. */
export interface AppSlot {
  label: string
  size_bytes: number
  running: boolean
  /** null if the slot is empty */
  image: { version: string; size_bytes: number } | null
}

/** GET /api/system: facts that stay the same until a restart or update */
export interface SystemInfo {
  chip: {
    model: string
    revision: string
    cores: number
    cpu_mhz: number
    mac: string | null
  }
  /** 0 if unknown */
  flash_bytes: number
  /** 0 if the board has no PSRAM */
  psram_bytes: number
  firmware: {
    version: string
    /** Differs for every build */
    build_id: string
    /** Can lag behind for uncommitted ("-dirty") builds; build_id never does */
    built: string
    idf: string
  }
  slots: AppSlot[]
}

/** GET /api/crash and POST /api/crash/clear: the saved crash dump in short, or null. */
export interface CrashInfo {
  crash: Crash | null
}

export interface Crash {
  /** What went wrong, in the firmware's words */
  reason: string
  task: string
  /** The build that crashed; compare with SystemInfo.firmware.build_id */
  build_id: string
  /** Code addresses, innermost call first */
  backtrace: string[]
  /** False if the trace is damaged; the last addresses may be wrong then */
  backtrace_ok: boolean
}

/** "empty": the car blocks the motors until the battery is charged. */
export type BatteryState = 'ok' | 'low' | 'empty'

/** Battery in GET /api/status: only the "present" flag when it is switched off (USB power). */
export type BatteryStatus =
  { present: true; voltage_mv: number; percent: number; state: BatteryState } | { present: false }

/** GET /api/status */
export interface Status {
  uptime_s: number
  heap: {
    internal: HeapRegion
    /** null if the board has no PSRAM */
    psram: HeapRegion | null
  }
  wifi: WifiStatus
  /** null if the battery can't be read */
  battery: BatteryStatus | null
  firmware: {
    version: string
    idf: string
    partition: string
    /** False during the first minutes of a new version; it may still be rolled back then */
    confirmed: boolean
  }
  reset_reason: string
}
