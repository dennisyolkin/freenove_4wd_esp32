import { letGo, steer, type Steering } from '../../state/drive'

/*
 * Driving with WASD or the arrow keys: hold to drive, release to stop.
 * Keys are identified by their place on the keyboard (event.code), so any layout works.
 */

const FORWARD = ['KeyW', 'ArrowUp']
const BACKWARD = ['KeyS', 'ArrowDown']
const LEFT = ['KeyA', 'ArrowLeft']
const RIGHT = ['KeyD', 'ArrowRight']
const DRIVE_KEYS = [...FORWARD, ...BACKWARD, ...LEFT, ...RIGHT]
const MODIFIERS = ['Meta', 'Control', 'Alt']

/** While moving, a gentler turn: a full one would make the inner wheels stand still. */
const TURN_WHILE_MOVING = 0.6

const pressed = new Set<string>()

function toSteering(): Steering {
  const any = (codes: string[]) => (codes.some((code) => pressed.has(code)) ? 1 : 0)
  const throttle = any(FORWARD) - any(BACKWARD)
  const turn = any(RIGHT) - any(LEFT)
  return { throttle, turn: throttle === 0 ? turn : turn * TURN_WHILE_MOVING }
}

function releaseAll(): void {
  if (pressed.size === 0) return
  pressed.clear()
  letGo()
}

function onKeyDown(event: KeyboardEvent): void {
  // macOS doesn't report the release of a key while Cmd is held: the car would keep driving.
  if (MODIFIERS.includes(event.key)) releaseAll()
  if (event.metaKey || event.ctrlKey || event.altKey || !DRIVE_KEYS.includes(event.code)) return
  // The arrow keys move a focused slider.
  if (event.target instanceof HTMLInputElement && event.code.startsWith('Arrow')) return
  event.preventDefault() // no page scrolling with the arrow keys
  if (event.repeat) return
  if (pressed.size === 0) letGo() // a fresh start, whatever happened before
  pressed.add(event.code)
  steer(toSteering())
}

function onKeyUp(event: KeyboardEvent): void {
  if (!pressed.delete(event.code)) return
  if (pressed.size === 0) letGo()
  else steer(toSteering())
}

/** Listen to the keys; returns the function that ends it. */
export function listenToDriveKeys(): () => void {
  window.addEventListener('keydown', onKeyDown)
  window.addEventListener('keyup', onKeyUp)
  // In both cases the key's release may go somewhere else.
  window.addEventListener('blur', releaseAll)
  window.addEventListener('contextmenu', releaseAll)
  return () => {
    window.removeEventListener('keydown', onKeyDown)
    window.removeEventListener('keyup', onKeyUp)
    window.removeEventListener('blur', releaseAll)
    window.removeEventListener('contextmenu', releaseAll)
    releaseAll()
  }
}
