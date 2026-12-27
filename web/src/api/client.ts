import { readMjpeg } from './mjpeg'
import type {
  BuzzerNote,
  BuzzerState,
  CameraInfo,
  CrashInfo,
  I2cScan,
  Distance,
  IrState,
  LedMatrix,
  Leds,
  LedsCommand,
  LightSensor,
  LineSensor,
  MotorCommand,
  MotorsState,
  ServoCommand,
  ServosState,
  Status,
  SystemInfo,
} from './types'

/** Give up on a request after this long; the car may be out of range. */
const REQUEST_TIMEOUT_MS = 3000
/** A snapshot starts the camera first (~1 s) and is a bigger answer. */
const SNAPSHOT_TIMEOUT_MS = 6000

/** Thrown for network failures, timeouts and non-2xx responses. */
export class ApiError extends Error {
  readonly httpStatus: number | undefined

  constructor(message: string, httpStatus?: number) {
    super(message)
    this.name = 'ApiError'
    this.httpStatus = httpStatus
  }
}

/** Send a request; throws an ApiError unless the car answers with success. */
async function request(path: string, init: RequestInit): Promise<Response> {
  let response: Response
  try {
    response = await fetch(path, init)
  } catch (cause) {
    throw new ApiError(`${path}: ${cause instanceof Error ? cause.message : 'network error'}`)
  }

  if (!response.ok) {
    // The firmware answers errors as {"error": "..."}; fall back to the status code.
    const body = (await response.json().catch(() => null)) as { error?: string } | null
    throw new ApiError(`${path}: ${body?.error ?? `HTTP ${response.status}`}`, response.status)
  }
  return response
}

/**
 * Call a JSON endpoint. `T` is a *generic* type parameter: the caller states what shape it expects.
 * Note: the `as T` cast is a promise to the compiler, not a runtime check — the C side must match types.ts.
 */
async function requestJson<T>(path: string, init: RequestInit = {}): Promise<T> {
  const signal = AbortSignal.timeout(REQUEST_TIMEOUT_MS)
  const response = await request(path, { ...init, signal })
  return (await response.json()) as T
}

function postJson<T>(path: string, body?: unknown): Promise<T> {
  return requestJson<T>(path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: body === undefined ? undefined : JSON.stringify(body),
  })
}

/** All calls to the car go through this object. */
export const api = {
  getStatus: () => requestJson<Status>('/api/status'),
  getSystem: () => requestJson<SystemInfo>('/api/system'),
  getCrash: () => requestJson<CrashInfo>('/api/crash'),
  clearCrash: () => postJson<CrashInfo>('/api/crash/clear'),
  getI2cScan: () => requestJson<I2cScan>('/api/i2c'),
  setMotors: (command: MotorCommand) => postJson<MotorsState>('/api/motors', command),
  stopMotors: () => postJson<MotorsState>('/api/motors/stop'),
  getServos: () => requestJson<ServosState>('/api/servos'),
  setServo: (command: ServoCommand) => postJson<ServosState>('/api/servos', command),
  getLineSensor: () => requestJson<LineSensor>('/api/line'),
  getMatrix: () => requestJson<LedMatrix>('/api/matrix'),
  setMatrix: (command: Partial<LedMatrix>) => postJson<LedMatrix>('/api/matrix', command),
  playBuzzer: (notes: BuzzerNote[]) => postJson<BuzzerState>('/api/buzzer', { notes }),
  stopBuzzer: () => postJson<BuzzerState>('/api/buzzer/stop'),
  getDistance: () => requestJson<Distance>('/api/distance'),
  getIr: () => requestJson<IrState>('/api/ir'),
  getLight: () => requestJson<LightSensor>('/api/light'),
  getLeds: () => requestJson<Leds>('/api/leds'),
  setLeds: (command: LedsCommand) => postJson<Leds>('/api/leds', command),
  ledsOff: () => postJson<Leds>('/api/leds/off'),
  getCamera: () => requestJson<CameraInfo>('/api/camera'),
  /** One JPEG. Starting a stopped camera takes ~1 s, and the car answers nothing else meanwhile. */
  getCameraSnapshot: async (): Promise<Blob> => {
    const signal = AbortSignal.timeout(SNAPSHOT_TIMEOUT_MS)
    return (await request('/api/camera.jpg', { signal })).blob()
  },
  /**
   * JPEG after JPEG, until `signal` aborts or the car ends it. Ends any other viewer's stream.
   * format=raw: Safari can't fetch() the stream under its usual content type.
   */
  async *streamCamera(signal: AbortSignal): AsyncGenerator<Blob> {
    const response = await request('/api/camera/stream?format=raw', { signal })
    if (response.body) yield* readMjpeg(response.body)
  },
}
