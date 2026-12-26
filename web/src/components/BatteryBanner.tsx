import { batteryState } from '../state/status'
import styles from './BatteryBanner.module.css'

/** Shown on every tab while the battery is low or empty, except while driving. */
export function BatteryBanner() {
  switch (batteryState.value) {
    case 'low':
      return (
        <div class={styles.low} role="status">
          Battery low: charge it soon.
        </div>
      )
    case 'empty':
      return (
        <div class={styles.empty} role="alert">
          Battery empty: switch the car off and charge it.
        </div>
      )
    default:
      return null
  }
}
