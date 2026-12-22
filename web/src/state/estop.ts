import { signal } from '@preact/signals'
import { api } from '../api/client'

/*
 * Emergency stop: motors and buzzer off, in one tap and without confirmation.
 * Motors also stop by themselves when commands stop arriving (each command has a duration),
 * so this is for anything still running from a command already sent.
 */

export type EstopState = 'idle' | 'sending' | 'stopped' | 'failed'

export const estopState = signal<EstopState>('idle')

/** How long "Stopped" / "Failed" stays on the button. */
const FEEDBACK_MS = 2000
let resetTimer: ReturnType<typeof setTimeout> | undefined

export async function emergencyStop(): Promise<void> {
  clearTimeout(resetTimer)
  estopState.value = 'sending'
  // Both at once: one failing must not delay or skip the other.
  const results = await Promise.allSettled([api.stopMotors(), api.stopBuzzer()])
  estopState.value = results.every((r) => r.status === 'fulfilled') ? 'stopped' : 'failed'
  resetTimer = setTimeout(() => (estopState.value = 'idle'), FEEDBACK_MS)
}
