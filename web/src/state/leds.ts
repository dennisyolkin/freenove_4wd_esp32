import { api } from '../api/client'
import type { Leds } from '../api/types'
import { createEditable } from './editable'

export const LED_BRIGHTNESS_MAX = 128 // limits the current; the firmware rejects more

/** Colors of the 12 RGB LEDs and their common brightness. */
export const ledsState = createEditable<Leds>(api.getLeds, api.setLeds)
