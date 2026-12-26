import { useEffect } from 'preact/hooks'
import { CardGrid } from '../../components/Card'
import { startSensorPolling, stopSensorPolling } from '../../state/sensors'
import { BatteryCard } from './BatteryCard'
import { BuzzerCard } from './BuzzerCard'
import { CameraCard } from './CameraCard'
import { DistanceCard } from './DistanceCard'
import { IrCard } from './IrCard'
import { LedsCard } from './LedsCard'
import { LightCard } from './LightCard'
import { LineCard } from './LineCard'
import { MatrixCard } from './MatrixCard'
import { MotorsCard } from './MotorsCard'
import { ServosCard } from './ServosCard'
import styles from './diagnostics.module.css'

/** One card per component of the car, to check that each one works. */
export function DiagnosticsTab() {
  // Poll the sensors only while this tab is open; the returned function runs when it closes.
  useEffect(() => {
    startSensorPolling()
    return stopSensorPolling
  }, [])

  return (
    <>
      <h2 class={styles.group}>Sensors</h2>
      <CardGrid>
        <DistanceCard />
        <LineCard />
        <LightCard />
        <IrCard />
        <BatteryCard />
      </CardGrid>
      <h2 class={styles.group}>Actuators</h2>
      <CardGrid>
        <MotorsCard />
        <ServosCard />
        <LedsCard />
        <BuzzerCard />
        <MatrixCard />
      </CardGrid>
      <h2 class={styles.group}>Camera</h2>
      <CardGrid>
        <CameraCard />
      </CardGrid>
    </>
  )
}
