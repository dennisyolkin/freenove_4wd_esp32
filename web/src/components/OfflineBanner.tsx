import { linkState } from '../state/link'
import { lastUpdated } from '../state/status'
import styles from './OfflineBanner.module.css'

/** Shown while the car doesn't answer; the values on screen are then the last known ones. */
export function OfflineBanner() {
  if (linkState.value !== 'offline') return null
  const last = lastUpdated.value
  return (
    <div class={styles.banner} role="alert">
      Car not responding.{' '}
      {last ? `Last update ${last.toLocaleTimeString()}.` : 'No data received yet.'}
    </div>
  )
}
