import { signal, type ReadonlySignal } from '@preact/signals'
import { api } from '../api/client'
import type { LedsCommand, Rgb } from '../api/types'
import { FRONT_LEDS, LED_COUNT } from './leds'

/*
 * Lights while driving: the RGB LEDs shine white at the front and red at the rear. The car keeps
 * them on until it is told otherwise, so they are switched off when driving ends.
 */

const WHITE: Rgb = [255, 255, 255]
const RED: Rgb = [255, 0, 0]
/** Half of the maximum. */
const BRIGHTNESS = 64

const LIGHTS_ON: LedsCommand = {
  brightness: BRIGHTNESS,
  leds: Array.from({ length: LED_COUNT }, (_, i) => (i < FRONT_LEDS ? WHITE : RED)),
}

const on = signal(false)
const error = signal<string | null>(null)

/** Switched on here; colors set on the Diagnostics tab don't count. */
export const lightsOn: ReadonlySignal<boolean> = on
export const lightsError: ReadonlySignal<string | null> = error

/** Requests run one after another, so that the last tap wins. */
let queue: Promise<void> = Promise.resolve()

function switchLights(next: boolean): void {
  on.value = next
  queue = queue.then(async () => {
    try {
      await (next ? api.setLeds(LIGHTS_ON) : api.ledsOff())
      error.value = null
    } catch (cause) {
      on.value = !next
      error.value = cause instanceof Error ? cause.message : String(cause)
    }
  })
}

export function toggleLights(): void {
  switchLights(!on.value)
}

/** Driving ends: switch the lights off if they were switched on here. */
export function endLights(): void {
  if (on.value) switchLights(false)
  error.value = null
}

/** The connection is back: the car may have restarted, with its lights off. */
export function restoreLights(): void {
  if (on.value) switchLights(true)
}

/** Another device took over, and the lights with it. */
export function forgetLights(): void {
  on.value = false
}
