import { batch, signal, type ReadonlySignal } from '@preact/signals'
import { api, ApiError } from '../api/client'
import type { Distance, IrState, LightSensor, LineSensor } from '../api/types'
import { linkState } from './link'
import { createPoller } from './polling'

/*
 * Live sensor readings, polled only while a component that shows them is on screen.
 *
 * One loop reads the sensors one after another. The car's web server handles one request at a
 * time and a distance reading takes ~180 ms (3 ultrasonic pings), so with a timer per sensor the
 * requests would queue up in the car, and an emergency stop would wait behind all of them.
 * This way it waits behind one at most.
 */

export interface Sensor<T> {
  /** Latest reading; null before the first one and while the sensor reports an error. */
  data: ReadonlySignal<T | null>
  /** Why the car couldn't read the sensor, e.g. "light sensor unavailable". */
  error: ReadonlySignal<string | null>
}

interface PolledSensor<T> extends Sensor<T> {
  read(): Promise<void>
}

function createSensor<T>(load: () => Promise<T>): PolledSensor<T> {
  const data = signal<T | null>(null)
  const error = signal<string | null>(null)

  async function read(): Promise<void> {
    try {
      const next = await load()
      batch(() => {
        data.value = next
        error.value = null
      })
    } catch (cause) {
      // Without an HTTP status the car didn't answer at all: a link problem, not this sensor's.
      if (!(cause instanceof ApiError) || cause.httpStatus === undefined) throw cause
      batch(() => {
        data.value = null // an old reading next to an error would look current
        error.value = cause.message
      })
    }
  }

  return { data, error, read }
}

const line = createSensor(api.getLineSensor)
const light = createSensor(api.getLight)
const ir = createSensor(api.getIr)
const distance = createSensor(api.getDistance)

/** Public view of the sensors: components read them, only the loop below updates them. */
export const lineSensor: Sensor<LineSensor> = line
export const lightSensor: Sensor<LightSensor> = light
export const irRemote: Sensor<IrState> = ir
export const distanceSensor: Sensor<Distance> = distance

/** Pause between rounds; leaves the car time for other requests. */
const ROUND_PAUSE_MS = 300

let active = false

async function readAll(): Promise<void> {
  // The status poll notices when the car is back; until then more requests would only time out.
  if (linkState.value === 'offline') return
  try {
    for (const sensor of [line, light, ir, distance]) {
      if (!active) return // the tab was closed during the round
      await sensor.read()
    }
  } catch {
    // No answer: skip the rest of the round and keep the last readings. The status bar and the
    // offline banner report link problems.
  }
}

const poller = createPoller(readAll, ROUND_PAUSE_MS)

export function startSensorPolling(): void {
  active = true
  poller.start()
}

export function stopSensorPolling(): void {
  active = false
  poller.stop()
}
