import { batch, signal, type ReadonlySignal } from '@preact/signals'
import { openDriveSocket, type DriveSocket } from '../api/driveSocket'
import type { DriveCommand } from '../api/types'

/*
 * Live driving. While the driver steers, the current command is repeated; each one expires in the
 * car after 500 ms, so the car stops by itself if the connection breaks.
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

const REPEAT_MS = 100
/** Without steering, a message this often shows whether the connection still works. */
const CHECK_MS = 1000
/** Give up on the connection when an answer, or the connection itself, takes longer. */
const TIMEOUT_MS = 2500
const RECONNECT_MS = 1000

export const SPEED_LIMIT = { min: 10, max: 100, step: 5, initial: 40 }

/** Percent of full speed at full throttle. */
export const speedLimit = signal(SPEED_LIMIT.initial)

const state = signal<DriveState>('off')
const speeds = signal<DriveCommand>({ left: 0, right: 0 })
const delay = signal<number | null>(null)
const error = signal<string | null>(null)

export const driveState: ReadonlySignal<DriveState> = state
/** The wheel speeds the car confirmed last. */
export const driveSpeeds: ReadonlySignal<DriveCommand> = speeds
/** How long the car took to answer the last message, in ms. */
export const driveDelayMs: ReadonlySignal<number | null> = delay
export const driveError: ReadonlySignal<string | null> = error

let socket: DriveSocket | null = null
let timer: ReturnType<typeof setInterval> | undefined
/** When the current state of the connection began (performance.now()). */
let since = 0
/** When each unanswered message was sent, oldest first. */
let unanswered: number[] = []
let lastSent = 0

/** Null while the driver doesn't steer. */
let steering: Steering | null = null
/** After an interruption the driver must let go first: the car must not start again by surprise. */
let mustLetGo = false

/** Turns steering into the speed of each side, in percent. */
export function toSpeeds({ throttle, turn }: Steering, limit: number): DriveCommand {
  const left = throttle + turn
  const right = throttle - turn
  // Scale both down together where one exceeds full speed, which keeps the shape of the curve.
  const scale = limit / Math.max(1, Math.abs(left), Math.abs(right))
  return { left: Math.round(left * scale), right: Math.round(right * scale) }
}

function send(command: DriveCommand | Record<string, never>): void {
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
    },
    onAnswer(answer) {
      const sent = unanswered.shift()
      batch(() => {
        if (sent !== undefined) delay.value = Math.round(performance.now() - sent)
        if ('error' in answer) {
          error.value = answer.error
          interrupt()
        } else {
          speeds.value = answer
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
  socket?.close()
  socket = null
  since = performance.now()
  batch(() => {
    state.value = next
    speeds.value = { left: 0, right: 0 }
    delay.value = null
  })
}

function tick(): void {
  const now = performance.now()
  if (state.value === 'ready') {
    if (unanswered.length > 0) {
      if (now - unanswered[0] > TIMEOUT_MS) disconnected('connecting')
    } else if (steering) {
      send(toSpeeds(steering, speedLimit.value))
    } else if (now - lastSent >= CHECK_MS) {
      send({})
    }
  } else if (state.value === 'connecting' && document.visibilityState === 'visible') {
    if (now - since > (socket ? TIMEOUT_MS : RECONNECT_MS)) connect()
  }
}

/** Connect, and take over from any other page that drives. */
export function startDriving(): void {
  stopDriving()
  timer = setInterval(tick, REPEAT_MS)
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
  if (mustLetGo || state.value !== 'ready') {
    mustLetGo = true // steering before the car is ready must not start it later
    return
  }
  const starting = !steering
  steering = next
  if (starting) {
    error.value = null
    if (unanswered.length === 0) send(toSpeeds(next, speedLimit.value)) // don't wait for the timer
  }
}

/** The driver released the controls. */
export function letGo(): void {
  if (steering) send({ left: 0, right: 0 })
  steering = null
  mustLetGo = false
}

/** Stop the car now, and ignore the controls until the driver lets go of them. */
export function interrupt(): void {
  // Stays set through a second interruption: the control may still be held from before the first.
  const stillHeld = mustLetGo || steering !== null
  letGo()
  mustLetGo = stillHeld
}
