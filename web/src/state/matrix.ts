import { api, ApiError } from '../api/client'
import type { LedMatrix } from '../api/types'
import { createEditable } from './editable'

export const MATRIX_BRIGHTNESS_MAX = 15

/** Being unplugged is normal: the servo head usually carries the ultrasonic sensor instead. */
export type MatrixState = { connected: false } | ({ connected: true } & LedMatrix)

async function load(): Promise<MatrixState> {
  try {
    return { connected: true, ...(await api.getMatrix()) }
  } catch (cause) {
    // 503 Service Unavailable: the car found no matrix when it started.
    if (cause instanceof ApiError && cause.httpStatus === 503) return { connected: false }
    throw cause
  }
}

async function send(state: MatrixState): Promise<void> {
  if (!state.connected) return
  await api.setMatrix({ rows: state.rows, brightness: state.brightness })
}

export const matrixState = createEditable(load, send)
