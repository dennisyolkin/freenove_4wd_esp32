import { useRef, useState } from 'preact/hooks'
import styles from './Joystick.module.css'

/** Both -1..1: x to the right, y up. */
export interface JoystickPosition {
  x: number
  y: number
}

interface Props {
  /** Shown on the knob, e.g. "Drive". */
  name: string
  /** Read by screen readers. */
  label: string
  disabled: boolean
  /** Called once when the knob is grabbed, before the first onMove. */
  onGrab(): void
  onMove(position: JoystickPosition): void
  onRelease(): void
}

const CENTER: JoystickPosition = { x: 0, y: 0 }
/** The knob's travel from the center, as a share of the pad's radius (see .knob). */
const TRAVEL = 0.6
/** Close to an axis counts as on it, so that it is easy to go exactly straight. */
const DEAD_ZONE = 0.12

/** Zero inside the dead zone, then rising smoothly from zero to 1. */
function withDeadZone(value: number): number {
  const size = Math.abs(value)
  return size < DEAD_ZONE ? 0 : (Math.sign(value) * (size - DEAD_ZONE)) / (1 - DEAD_ZONE)
}

/** A knob to drag with a finger or the mouse; it springs back when released. */
export function Joystick({ name, label, disabled, onGrab, onMove, onRelease }: Props) {
  const [knob, setKnob] = useState(CENTER)
  const held = useRef<number | null>(null) // the pointer that holds the knob

  function move(event: PointerEvent & { currentTarget: HTMLElement }): void {
    const pad = event.currentTarget.getBoundingClientRect()
    const travel = (pad.width / 2) * TRAVEL
    const x = (event.clientX - (pad.left + pad.width / 2)) / travel
    const y = (pad.top + pad.height / 2 - event.clientY) / travel // up is positive
    const outside = Math.max(1, Math.hypot(x, y)) // keep the knob inside the circle
    const position = { x: x / outside, y: y / outside }
    setKnob(position)
    onMove({ x: withDeadZone(position.x), y: withDeadZone(position.y) })
  }

  function release(event: PointerEvent): void {
    if (event.pointerId !== held.current) return // another finger
    held.current = null
    setKnob(CENTER)
    onRelease()
  }

  return (
    <div
      class={`${styles.pad} ${disabled ? styles.disabled : ''}`}
      role="img"
      aria-label={label}
      onPointerDown={(event) => {
        if (disabled || event.button !== 0 || held.current !== null) return
        held.current = event.pointerId
        // Keep getting this pointer's events when it moves outside the pad.
        event.currentTarget.setPointerCapture(event.pointerId)
        onGrab()
        move(event)
      }}
      onPointerMove={(event) => {
        if (event.pointerId === held.current) move(event)
      }}
      onPointerUp={release}
      onPointerCancel={release}
      onLostPointerCapture={release}
      onContextMenu={(event) => event.preventDefault()} // a long press opens it on phones
    >
      <div
        class={styles.knob}
        style={{
          left: `${50 + knob.x * TRAVEL * 50}%`,
          top: `${50 - knob.y * TRAVEL * 50}%`,
        }}
      >
        {name}
      </div>
    </div>
  )
}
