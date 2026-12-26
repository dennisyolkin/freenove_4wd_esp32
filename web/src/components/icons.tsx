/*
 * The few icons the UI needs, as inline SVG: no icon library, no extra request to the car.
 * They are drawn with `currentColor`, so they take the text color of their parent.
 * Decorative by default (aria-hidden); the surrounding element carries the label.
 */

type IconProps = { class?: string }

function Svg({ class: className, children }: IconProps & { children: preact.ComponentChildren }) {
  return (
    <svg
      class={className}
      viewBox="0 0 24 24"
      width="20"
      height="20"
      fill="none"
      stroke="currentColor"
      stroke-width="2"
      stroke-linecap="round"
      stroke-linejoin="round"
      aria-hidden="true"
    >
      {children}
    </svg>
  )
}

/** Wi-Fi fan with 0..4 bars filled; unfilled arcs are drawn faint. */
export function WifiIcon({ bars, ...props }: IconProps & { bars: number }) {
  const arcs = [
    'M12 19.5h.01', // dot
    'M9.2 16.2a4 4 0 0 1 5.6 0',
    'M6.3 13.2a8 8 0 0 1 11.4 0',
    'M3.4 10.2a12 12 0 0 1 17.2 0',
  ]
  return (
    <Svg {...props}>
      {arcs.map((d, i) => (
        <path key={d} d={d} opacity={i < bars ? 1 : 0.25} />
      ))}
    </Svg>
  )
}

/** Battery outline with a fill bar for `level` (0..1). */
export function BatteryIcon({ level, ...props }: IconProps & { level: number }) {
  const width = Math.max(0, Math.min(1, level)) * 13
  return (
    <Svg {...props}>
      <rect x="2" y="7" width="17" height="10" rx="2" />
      <path d="M22 11v2" />
      {width > 0 && (
        <rect x="4" y="9" width={width} height="6" rx="0.5" fill="currentColor" stroke="none" />
      )}
    </Svg>
  )
}

/** USB plug: running on USB power, no battery. */
export function PlugIcon(props: IconProps) {
  return (
    <Svg {...props}>
      <path d="M9 2v5M15 2v5M6 7h12v4a6 6 0 0 1-12 0zM12 17v5" />
    </Svg>
  )
}

/** Octagon with a bar: emergency stop. */
export function StopIcon(props: IconProps) {
  return (
    <Svg {...props}>
      <path d="M8 2h8l6 6v8l-6 6H8l-6-6V8z" />
      <path d="M8 12h8" />
    </Svg>
  )
}

/** Steering wheel: driving. */
export function SteeringIcon(props: IconProps) {
  return (
    <Svg {...props}>
      <circle cx="12" cy="12" r="9.5" />
      <circle cx="12" cy="12" r="2.5" />
      <path d="M2.8 10.5l6.7 1M21.2 10.5l-6.7 1M12 14.5v7" />
    </Svg>
  )
}

/** Pulse line: diagnostics. */
export function PulseIcon(props: IconProps) {
  return (
    <Svg {...props}>
      <path d="M3 12h4l3-8 4 16 3-8h4" />
    </Svg>
  )
}

/** Chip: system information. */
export function ChipIcon(props: IconProps) {
  return (
    <Svg {...props}>
      <rect x="6" y="6" width="12" height="12" rx="2" />
      <path d="M10 2v4M14 2v4M10 18v4M14 18v4M2 10h4M2 14h4M18 10h4M18 14h4" />
    </Svg>
  )
}
