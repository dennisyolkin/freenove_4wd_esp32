import { signal, type ReadonlySignal } from '@preact/signals'
import { api } from '../api/client'
import type { ServoName } from '../api/types'
import { createCommandSender } from './commandSender'
import { createResource } from './resource'

/** Angles set here since the servos were last loaded; they go ahead of the loaded ones. */
const targets = signal<Partial<Record<ServoName, number>>>({})
export const servoTargets: ReadonlySignal<Partial<Record<ServoName, number>>> = targets

const error = signal<string | null>(null)
export const servoError: ReadonlySignal<string | null> = error

/** Limits and last commanded angles. */
export const servosState = createResource(async () => {
  const state = await api.getServos()
  targets.value = {}
  return state
})

/** One sender per servo, so that a new pan angle doesn't replace a waiting tilt angle. */
const senders = {
  pan: createCommandSender((angle: number) => api.setServo({ servo: 'pan', angle })),
  tilt: createCommandSender((angle: number) => api.setServo({ servo: 'tilt', angle })),
}

/** Move a servo. Can be called for every step of a dragged slider. */
export async function moveServo(servo: ServoName, angle: number): Promise<void> {
  targets.value = { ...targets.value, [servo]: angle }
  error.value = null
  try {
    await senders[servo].submit(angle)
  } catch (cause) {
    error.value = cause instanceof Error ? cause.message : String(cause)
    void servosState.reload() // back to the angle the car really has
  }
}
