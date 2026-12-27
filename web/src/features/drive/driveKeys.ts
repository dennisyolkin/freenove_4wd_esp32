import {
  driveState,
  letGo,
  letGoOfHead,
  letGoOfHorn,
  soundHorn,
  steer,
  turnHead,
} from '../../state/drive'
import { toggleLights } from '../../state/lights'

/*
 * Keyboard control: the arrow keys drive, W A S D turns the head, H sounds the horn; all act while a
 * key is held. L switches the lights on and off.
 * Keys are identified by their place on the keyboard (event.code), so any layout works.
 */

/** Four keys that act like a joystick: x to the right, y up, each -1, 0 or 1. */
interface KeyGroup {
  up: string
  down: string
  left: string
  right: string
  onMove(x: number, y: number): void
  onRelease(): void
}

/** While moving, a gentler turn: a full one would make the inner wheels stand still. */
const TURN_WHILE_MOVING = 0.6

const GROUPS: KeyGroup[] = [
  {
    up: 'ArrowUp',
    down: 'ArrowDown',
    left: 'ArrowLeft',
    right: 'ArrowRight',
    onMove: (x, y) => steer({ throttle: y, turn: y === 0 ? x : x * TURN_WHILE_MOVING }),
    onRelease: letGo,
  },
  {
    up: 'KeyW',
    down: 'KeyS',
    left: 'KeyA',
    right: 'KeyD',
    onMove: (x, y) => turnHead({ pan: x, tilt: y }),
    onRelease: letGoOfHead,
  },
]

const HORN = 'KeyH'
const LIGHTS = 'KeyL'

const MODIFIERS = ['Meta', 'Control', 'Alt']

const pressed = new Set<string>()

const codesOf = ({ up, down, left, right }: KeyGroup) => [up, down, left, right]
const groupOf = (code: string) => GROUPS.find((group) => codesOf(group).includes(code))
const isHeld = (group: KeyGroup) => codesOf(group).some((code) => pressed.has(code))

function move(group: KeyGroup): void {
  const is = (code: string) => (pressed.has(code) ? 1 : 0)
  group.onMove(is(group.right) - is(group.left), is(group.up) - is(group.down))
}

function releaseAll(): void {
  const held = GROUPS.filter(isHeld)
  pressed.clear()
  for (const group of held) group.onRelease()
  letGoOfHorn()
}

function onKeyDown(event: KeyboardEvent): void {
  // macOS doesn't report the release of a key while Cmd is held: the car would keep driving.
  if (MODIFIERS.includes(event.key)) releaseAll()
  if (event.metaKey || event.ctrlKey || event.altKey) return
  if (event.code === HORN && !event.repeat) {
    letGoOfHorn() // a fresh start, whatever happened before
    soundHorn()
  }
  if (event.code === LIGHTS && !event.repeat && driveState.value === 'ready') toggleLights()
  const group = groupOf(event.code)
  if (!group) return
  // The arrow keys move a focused slider.
  if (event.target instanceof HTMLInputElement && event.code.startsWith('Arrow')) return
  event.preventDefault() // no page scrolling with the arrow keys
  if (event.repeat) return
  if (!isHeld(group)) group.onRelease() // a fresh start, whatever happened before
  pressed.add(event.code)
  move(group)
}

function onKeyUp(event: KeyboardEvent): void {
  if (event.code === HORN) letGoOfHorn()
  const group = groupOf(event.code)
  if (!group || !pressed.delete(event.code)) return
  if (isHeld(group)) move(group)
  else group.onRelease()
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
