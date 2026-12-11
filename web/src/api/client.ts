import type { I2cScan, Status } from './types'

/** Give up on a request after this long; the car may be out of range. */
const REQUEST_TIMEOUT_MS = 3000

/** Thrown for network failures, timeouts and non-2xx responses. */
export class ApiError extends Error {
  readonly httpStatus: number | undefined

  constructor(message: string, httpStatus?: number) {
    super(message)
    this.name = 'ApiError'
    this.httpStatus = httpStatus
  }
}

/**
 * GET a JSON endpoint. `T` is a *generic* type parameter: the caller states what shape it expects.
 * Note: the `as T` cast is a promise to the compiler, not a runtime check — the C side must match types.ts.
 */
async function getJson<T>(path: string): Promise<T> {
  let response: Response
  try {
    response = await fetch(path, { signal: AbortSignal.timeout(REQUEST_TIMEOUT_MS) })
  } catch (cause) {
    throw new ApiError(`${path}: ${cause instanceof Error ? cause.message : 'network error'}`)
  }

  if (!response.ok) {
    throw new ApiError(`${path}: HTTP ${response.status}`, response.status)
  }
  return (await response.json()) as T
}

/** All calls to the car go through this object. */
export const api = {
  getStatus: () => getJson<Status>('/api/status'),
  getI2cScan: () => getJson<I2cScan>('/api/i2c'),
}
