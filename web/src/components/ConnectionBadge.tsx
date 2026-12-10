import { connection, type Connection } from '../state/status'
import styles from './ConnectionBadge.module.css'

const LABELS: Record<Connection, string> = {
  connecting: 'Connecting…',
  online: 'Online',
  offline: 'Connection lost',
}

/** Shows whether the car is answering API requests. */
export function ConnectionBadge() {
  const state = connection.value // reading .value subscribes this component to the signal
  return (
    <span class={`${styles.badge} ${styles[state]}`} role="status">
      <span class={styles.dot} aria-hidden="true" />
      {LABELS[state]}
    </span>
  )
}
