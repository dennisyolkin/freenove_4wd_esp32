import type { ComponentChildren } from 'preact'
import styles from './HoldButton.module.css'

interface Props {
  /** Read by screen readers, e.g. "M1 forward". */
  label: string
  /** Shown as pressed. */
  active: boolean
  class?: string
  /** Also works for a second finger, while the first one holds something else, e.g. a joystick. */
  anyFinger?: boolean
  onPress(): void
  /** Can also be called when the button isn't held. */
  onRelease(): void
  children: ComponentChildren
}

const isPressKey = (key: string) => key === ' ' || key === 'Enter'

/** Acts for as long as it is held, by mouse, finger or keyboard (Space or Enter). */
export function HoldButton({
  label,
  active,
  class: className = '',
  anyFinger = false,
  onPress,
  onRelease,
  children,
}: Props) {
  return (
    <button
      type="button"
      class={`${styles.button} ${active ? styles.active : ''} ${className}`}
      aria-label={label}
      aria-pressed={active}
      onPointerDown={(event) => {
        if (event.button !== 0) return // left mouse button only
        if (!event.isPrimary && !anyFinger) return
        // Touch ties the pointer to the button until it lifts; undo that, so that sliding off
        // the button fires pointerleave, as it does with a mouse.
        if (event.currentTarget.hasPointerCapture(event.pointerId)) {
          event.currentTarget.releasePointerCapture(event.pointerId)
        }
        onPress()
      }}
      onPointerUp={onRelease}
      onPointerLeave={onRelease}
      onPointerCancel={onRelease}
      onKeyDown={(event) => {
        if (!isPressKey(event.key)) return
        event.preventDefault() // no page scrolling with Space
        if (!event.repeat) onPress()
      }}
      onKeyUp={(event) => {
        if (isPressKey(event.key)) onRelease()
      }}
      onBlur={onRelease}
      onContextMenu={(event) => event.preventDefault()} // a long press opens it on phones
    >
      {children}
    </button>
  )
}
