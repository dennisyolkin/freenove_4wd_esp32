import { batch, signal, type ReadonlySignal } from '@preact/signals'
import { openDriveSocket, type DriveSocket } from '../api/driveSocket'
import type { DriveCommand, WheelSpeeds } from '../api/types'
import {
  forgetHeadAngles,
  interruptHead,
  letGoOfHead,
  loadHeadLimits,
  moveHead,
  nextHeadAngles,
  reportHeadAngles,
  type HeadMotion,
} from './head'
import { createHeldControl } from './heldControl'

/*
 * Live driving, with the horn, and turning the head on the way (see head.ts). While the driver steers, the current
 * command is repeated; each one expires in the car after 500 ms, so the car stops by itself if the
 * connection breaks.
 *
 * The page waits for the car's answer before it repeats the command: on a slow link, old commands
 * then can't pile up on the way. Only a stop is sent at once, whatever is still on its way.
 */

export type DriveState =
  | 'off'
  | 'connecting' // also after the connection broke; retries by itself
  | 'ready'
  | 'takenOver' // another page drives now; doesn't reconnect by itself

/** Where the driver points: both -1..1. */
export interface Steering {
  /** 1 = full speed forward, -1 = backward */
  throttle: number
  /** 1 = nose to the right, -1 = to the left; without throttle the car turns on the spot */
  turn: number
}

/** How often to look for something to send: often enough for the head to turn smoothly. */
const TICK_MS = 50
/** Repeat the drive command after this long; a little less than two ticks, since timers vary. */
const REPEAT_MS = 90
/** Without steering, a message this often: shows whether the connection works, and gets the distance. */
const CHECK_MS = 300
/** Give up on the connection when an answer, or the connection itself, takes longer. */
const TIMEOUT_MS = 2500
const RECONNECT_MS = 1000

export const SPEED_LIMIT = { min: 10, max: 100, step: 5, initial: 40 }

/** Percent of full speed at full throttle. */
export const speedLimit = signal(SPEED_LIMIT.initial)

const state = signal<DriveState>('off')
const delay = signal<number | null>(null)
const error = signal<string | null>(null)
const distance = signal<number | null | undefined>(undefined)

export const driveState: ReadonlySignal<DriveState> = state
/** How long the car took to answer the last message, in ms. */
export const driveDelayMs: ReadonlySignal<number | null> = delay
export const driveError: ReadonlySignal<string | null> = error
/** Distance in mm where the head points; null = no echo, undefined = no reading. */
export const driveDistance: ReadonlySignal<number | null | undefined> = distance

let socket: DriveSocket | null = null
let timer: ReturnType<typeof setInterval> | undefined
/** When the current state of the connection began (performance.now()). */
let since = 0
/** When each unanswered message was sent, oldest first. */
let unanswered: number[] = []
let lastSent = 0

const steering = createHeldControl<Steering>()
const horn = createHeldControl<true>()
const sounding = signal(false)
/** The horn button or key is held, and the car sounds. */
export const hornOn: ReadonlySignal<boolean> = sounding

/** Turns steering into the speed of each side, in percent. */
export function toSpeeds({ throttle, turn }: Steering, limit: number): WheelSpeeds {
  const left = throttle + turn
  const right = throttle - turn
  // Scale both down together where one exceeds full speed, which keeps the shape of the curve.
  const scale = limit / Math.max(1, Math.abs(left), Math.abs(right))
  return { left: Math.round(left * scale), right: Math.round(right * scale) }
}

function send(command: DriveCommand): void {
  if (state.value !== 'ready' || !socket) return
  lastSent = performance.now()
  unanswered.push(lastSent)
  socket.send(command)
}

function connect(): void {
  socket?.close()
  unanswered = []
  since = performance.now()
  state.value = 'connecting'
  socket = openDriveSocket({
    onOpen() {
      state.value = 'ready'
      send({})
      loadHeadLimits().catch(() => {
        // Without them the head can't be turned; tried again with the next connection.
      })
    },
    onAnswer(answer) {
      const sent = unanswered.shift()
      batch(() => {
        if (sent !== undefined) delay.value = Math.round(performance.now() - sent)
        if ('error' in answer) {
          error.value = answer.error
          interrupt()
        } else {
          distance.value = answer.distance_mm
          if (unanswered.length === 0) reportHeadAngles(answer)
        }
      })
    },
    onTakenOver: () => disconnected('takenOver'),
    onClose: () => disconnected('connecting'),
  })
}

/** End the connection; the car has stopped or will within 500 ms. */
function disconnected(next: DriveState): void {
  interrupt()
  forgetHeadAngles()
  socket?.close()
  socket = null
  since = performance.now()
  batch(() => {
    state.value = next
    delay.value = null
    distance.value = undefined
  })
}

function tick(): void {
  const now = performance.now()
  if (state.value === 'ready') {
    if (unanswered.length > 0) {
      if (now - unanswered[0] > TIMEOUT_MS) disconnected('connecting')
      return
    }
    const head = nextHeadAngles()
    const wheels = steering.value && toSpeeds(steering.value, speedLimit.value)
    if (head || now - lastSent >= (wheels || horn.value ? REPEAT_MS : CHECK_MS)) {
      send({ ...wheels, ...head, ...(horn.value && { horn: true }) })
    }
  } else if (state.value === 'connecting' && document.visibilityState === 'visible') {
    if (now - since > (socket ? TIMEOUT_MS : RECONNECT_MS)) connect()
  }
}

/** Connect, and take over from any other page that drives. */
export function startDriving(): void {
  stopDriving()
  timer = setInterval(tick, TICK_MS)
  // Leaving the page counts as letting go: it may never see the "up" event then.
  window.addEventListener('blur', interrupt)
  document.addEventListener('visibilitychange', interrupt)
  error.value = null
  connect()
}

/** Stop the car and disconnect. */
export function stopDriving(): void {
  interrupt()
  clearInterval(timer)
  window.removeEventListener('blur', interrupt)
  document.removeEventListener('visibilitychange', interrupt)
  disconnected('off')
}

/** Drive like this until the next call, or until letGo(). */
export function steer(next: Steering): void {
  const starting = !steering.value
  steering.hold(next, state.value === 'ready')
  if (starting && steering.value) {
    error.value = null
    if (unanswered.length === 0) send(toSpeeds(next, speedLimit.value)) // don't wait for the timer
  }
}

/** The driver released the driving control. */
export function letGo(): void {
  if (steering.value) send({ left: 0, right: 0 })
  steering.letGo()
}

/** Turn the head like this until the next call, or until letGoOfHead(). */
export function turnHead(next: HeadMotion): void {
  moveHead(next, state.value === 'ready')
}

export { letGoOfHead }

/** Sound the horn until letGoOfHorn(). Like driving, it ends by itself if the connection breaks. */
export function soundHorn(): void {
  if (horn.value) return
  horn.hold(true, state.value === 'ready')
  sounding.value = horn.value !== null
  if (horn.value) send({ horn: true })
}

export function letGoOfHorn(): void {
  if (horn.value) send({ horn: false })
  horn.letGo()
  sounding.value = false
}

/** Stop the car, the head and the horn now, and ignore the controls until the driver lets go of them. */
export function interrupt(): void {
  if (steering.value) send({ left: 0, right: 0 })
  steering.interrupt()
  interruptHead()
  if (horn.value) send({ horn: false })
  horn.interrupt()
  sounding.value = false
}
