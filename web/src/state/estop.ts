import { signal } from '@preact/signals'
import { api } from '../api/client'
import { interrupt } from './drive'
import { cancelMotors } from './motors'

/*
 * Emergency stop: motors and buzzer off, in one tap and without confirmation.
 * It also ends a held motor button and driving, which would otherwise start the motors again.
 */

export type EstopState = 'idle' | 'sending' | 'stopped' | 'failed'

export const estopState = signal<EstopState>('idle')

/** How long "Stopped" / "Failed" stays on the button. */
const FEEDBACK_MS = 2000
let resetTimer: ReturnType<typeof setTimeout> | undefined

export async function emergencyStop(): Promise<void> {
  clearTimeout(resetTimer)
  estopState.value = 'sending'
  interrupt() // sends its own stop, which also catches a drive command still on its way
  // All at once: one failing must not delay or skip the others.
  const results = await Promise.allSettled([cancelMotors(), api.stopMotors(), api.stopBuzzer()])
  estopState.value = results.every((r) => r.status === 'fulfilled') ? 'stopped' : 'failed'
  resetTimer = setTimeout(() => (estopState.value = 'idle'), FEEDBACK_MS)
}
