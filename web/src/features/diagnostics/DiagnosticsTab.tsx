import { useEffect } from 'preact/hooks'
import { CardGrid } from '../../components/Card'
import { startSensorPolling, stopSensorPolling } from '../../state/sensors'
import { BatteryCard } from './BatteryCard'
import { DistanceCard } from './DistanceCard'
import { IrCard } from './IrCard'
import { LightCard } from './LightCard'
import { LineCard } from './LineCard'
import { MotorsCard } from './MotorsCard'
import { ServosCard } from './ServosCard'

/** One card per component of the car, to check that each one works. */
export function DiagnosticsTab() {
  // Poll the sensors only while this tab is open; the returned function runs when it closes.
  useEffect(() => {
    startSensorPolling()
    return stopSensorPolling
  }, [])

  return (
    <CardGrid>
      <DistanceCard />
      <LineCard />
      <LightCard />
      <IrCard />
      <BatteryCard />
      <MotorsCard />
      <ServosCard />
    </CardGrid>
  )
}
