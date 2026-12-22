import type { ComponentChildren } from 'preact'
import styles from './Meter.module.css'

/** Fill levels (0..1) that change the color. */
const WARN_AT = 0.8
const CRITICAL_AT = 0.9

interface Props {
  label: string
  used: number
  total: number
  /** Highest use so far, drawn as a tick on the bar. */
  peak?: number
  /** Text on the right of the label, e.g. "120 KB of 290 KB". */
  value: string
  /** Extra line below the bar. */
  children?: ComponentChildren
}

/** Usage bar: how much of something limited is taken. */
export function Meter({ label, used, total, peak, value, children }: Props) {
  const fraction = total > 0 ? Math.min(1, used / total) : 0
  const level = fraction >= CRITICAL_AT ? styles.critical : fraction >= WARN_AT ? styles.warn : ''
  return (
    <div class={styles.meter}>
      <div class={styles.header}>
        <span>{label}</span>
        <span>{value}</span>
      </div>
      <div
        class={`${styles.track} ${level}`}
        role="meter"
        aria-label={label}
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={Math.round(fraction * 100)}
        aria-valuetext={value}
      >
        <div class={styles.fill} style={{ width: `${fraction * 100}%` }} />
        {peak !== undefined && total > 0 && (
          <div class={styles.peak} style={{ left: `${Math.min(1, peak / total) * 100}%` }} />
        )}
      </div>
      {children && <div class={styles.note}>{children}</div>}
    </div>
  )
}
