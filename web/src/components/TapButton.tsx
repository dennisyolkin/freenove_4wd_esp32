import type { ComponentChildren } from 'preact'

interface Props {
  class?: string
  disabled?: boolean
  /** For a button that switches something on and off: whether it is on. */
  pressed?: boolean
  onTap(): void
  children: ComponentChildren
}

/**
 * Acts as soon as it is touched, also while another finger holds a joystick: browsers send no
 * "click" for a second finger.
 */
export function TapButton({ class: className, disabled, pressed, onTap, children }: Props) {
  return (
    <button
      type="button"
      class={className}
      disabled={disabled}
      aria-pressed={pressed}
      onPointerDown={(event) => {
        if (event.button === 0 && !disabled) onTap()
      }}
      onClick={(event) => {
        // The click that follows a touch counts 1 or more; 0 means the keyboard (Space, Enter).
        if (event.detail === 0) onTap()
      }}
    >
      {children}
    </button>
  )
}
