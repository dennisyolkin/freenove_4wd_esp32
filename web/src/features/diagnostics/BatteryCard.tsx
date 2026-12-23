import type { BatteryStatus } from '../../api/types'
import { Card } from '../../components/Card'
import { status } from '../../state/status'
import styles from './diagnostics.module.css'

/** Battery voltage, from the status poll that also feeds the status bar. */
export function BatteryCard() {
  const current = status.value
  return (
    <Card title="Battery">
      {current ? (
        <BatteryReading battery={current.battery} />
      ) : (
        <p class={styles.note}>Waiting for the car…</p>
      )}
    </Card>
  )
}

function BatteryReading({ battery }: { battery: BatteryStatus | null }) {
  if (battery === null) {
    return (
      <p class={styles.error} role="alert">
        Can't read the battery voltage.
      </p>
    )
  }
  if (!battery.present) {
    return (
      <>
        <p class={styles.value}>USB power</p>
        <p class={styles.note}>No battery voltage: the battery is switched off or missing.</p>
      </>
    )
  }
  return (
    <>
      <p class={styles.value}>{(battery.voltage_mv / 1000).toFixed(2)} V</p>
      <p class={styles.detail}>About {battery.percent}% charged</p>
      <p class={styles.note}>
        Estimated from the voltage, which drops while the motors draw current.
      </p>
    </>
  )
}
