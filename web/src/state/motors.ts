import { signal, type ReadonlySignal } from '@preact/signals'
import { api } from '../api/client'
import type { MotorCommand, Wheel } from '../api/types'
import { createCommandSender } from './commandSender'

/*
 * Hold-to-run motors: while a button is held, a short run command is repeated; releasing it sends
 * a stop. If the stop gets lost (Wi-Fi gone, browser closed), the last command runs out by itself.
 */

export type MotorTarget = Wheel | 'all'
/** 1 = forward, -1 = backward */
export type Direction = 1 | -1

export interface Hold {
  target: MotorTarget
  direction: Direction
}

/** How often the run command is repeated while a button is held. */
const REPEAT_MS = 250
/** How long each command lasts: long enough to bridge one slow answer (up to ~0.5 s). */
const RUN_MS = 800

export const MOTOR_SPEED = { min: 10, max: 100, step: 5, initial: 40 }

/** Percent, for the next command; changing it during a hold takes effect at the next repeat. */
export const motorSpeed = signal(MOTOR_SPEED.initial)

const held = signal<Hold | null>(null)
/** The button that is running motors now, if any. */
export const motorHold: ReadonlySignal<Hold | null> = held

const error = signal<string | null>(null)
export const motorError: ReadonlySignal<string | null> = error

type Command = MotorCommand | 'stop'

const sender = createCommandSender((command: Command) =>
  command === 'stop' ? api.stopMotors() : api.setMotors(command),
)

let repeatTimer: ReturnType<typeof setInterval> | undefined

function runCommand({ target, direction }: Hold): MotorCommand {
  const speed = direction * motorSpeed.value
  return target === 'all'
    ? { left: speed, right: speed, duration_ms: RUN_MS }
    : { wheel: target, speed, duration_ms: RUN_MS }
}

function sendRun(hold: Hold): void {
  sender.submit(runCommand(hold)).catch((cause: unknown) => {
    error.value = cause instanceof Error ? cause.message : String(cause)
    // Don't keep trying: the motors would start by surprise when the car is back.
    if (held.value === hold) releaseMotors()
  })
}

/** Run until released. Replaces the current hold, if any. */
export function holdMotors(hold: Hold): void {
  endHold()
  error.value = null
  held.value = hold
  // Leaving the page counts as releasing: the button may never see its own "up" event then.
  window.addEventListener('blur', releaseMotors)
  document.addEventListener('visibilitychange', releaseMotors)
  sendRun(hold)
  repeatTimer = setInterval(() => sendRun(hold), REPEAT_MS)
}

function endHold(): void {
  clearInterval(repeatTimer)
  window.removeEventListener('blur', releaseMotors)
  document.removeEventListener('visibilitychange', releaseMotors)
  held.value = null
}

/** End the hold and stop the motors. Does nothing if no button is held. */
export function releaseMotors(): void {
  if (!held.value) return
  endHold()
  sender.submit('stop').catch(() => {
    // The last run command expires on its own within RUN_MS.
  })
}

/**
 * For the emergency stop, which sends its own stop at once: end the hold, so that it doesn't
 * start the motors again. A run command that is still on its way could arrive after that stop,
 * so in that case another stop follows it.
 */
export async function cancelMotors(): Promise<void> {
  endHold()
  if (sender.busy()) await sender.submit('stop')
}
