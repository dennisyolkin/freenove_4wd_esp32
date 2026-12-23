import type { ComponentChildren } from 'preact'
import type { Sensor } from '../../state/sensors'
import styles from './diagnostics.module.css'

interface Props<T> {
  sensor: Sensor<T>
  /** Renders the reading; called only when there is one. */
  children: (reading: T) => ComponentChildren
}

/** Shows a sensor's live reading, or why there is none. */
export function SensorView<T>({ sensor, children }: Props<T>) {
  const error = sensor.error.value
  const data = sensor.data.value
  if (error !== null) {
    return (
      <p class={styles.error} role="alert">
        Can't read the sensor: {error}
      </p>
    )
  }
  if (data === null) return <p class={styles.note}>Waiting for the car…</p>
  return <>{children(data)}</>
}
