import { api } from '../api/client'
import type { Servo, ServoName } from '../api/types'
import { createEditable, type Editable } from './editable'

/** Both servos were assembled at this angle; the car also moves them there when it starts. */
export const CENTER_DEG = 90

/** One per servo, so that a new pan angle doesn't replace a waiting tilt angle. */
function createServo(name: ServoName): Editable<Servo> {
  async function load(): Promise<Servo> {
    const servo = (await api.getServos()).servos.find((s) => s.name === name)
    if (!servo) throw new Error(`the car has no ${name} servo`)
    return servo
  }
  return createEditable(load, ({ angle }) => api.setServo({ servo: name, angle }))
}

/** Limits and last commanded angle of each servo. */
export const panServo = createServo('pan')
export const tiltServo = createServo('tilt')
