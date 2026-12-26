/*
 * A control that acts only while it is held, such as a joystick or a key.
 *
 * After an interruption (emergency stop, broken connection, another window in front) it stays
 * without effect until it is let go: nothing must start moving again by surprise.
 */

export interface HeldControl<T> {
  /** What the driver asks for now; null while nothing is held, or after an interruption. */
  readonly value: T | null
  /** Ask for `next` until the next call. Counts as an interruption while not `allowed`. */
  hold(next: T, allowed: boolean): void
  letGo(): void
  interrupt(): void
}

export function createHeldControl<T>(): HeldControl<T> {
  let value: T | null = null
  let mustLetGo = false
  return {
    get value() {
      return value
    },
    hold(next, allowed) {
      if (!allowed) mustLetGo = true // it must not start later, when it is allowed again
      if (!mustLetGo) value = next
    },
    letGo() {
      value = null
      mustLetGo = false
    },
    interrupt() {
      // Stays set through a second interruption: it may still be held from before the first.
      mustLetGo = mustLetGo || value !== null
      value = null
    },
  }
}
