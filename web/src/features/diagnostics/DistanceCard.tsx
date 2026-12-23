import { Card } from '../../components/Card'
import { distanceSensor } from '../../state/sensors'
import { SensorView } from './SensorView'
import styles from './diagnostics.module.css'

/** The sensor measures reliably up to here; it is also the full width of the bar. */
const RELIABLE_MM = 2000

/** Ultrasonic sensor on the servo head. */
export function DistanceCard() {
  return (
    <Card title="Distance">
      <SensorView sensor={distanceSensor}>
        {({ distance_mm }) => <DistanceReading mm={distance_mm} />}
      </SensorView>
    </Card>
  )
}

function DistanceReading({ mm }: { mm: number | null }) {
  const text = mm === null ? 'Nothing in range' : `${(mm / 10).toFixed(1)} cm`
  const fraction = mm === null ? 0 : Math.min(1, mm / RELIABLE_MM)
  return (
    <>
      <p class={styles.value}>{text}</p>
      <div
        class={styles.track}
        role="meter"
        aria-label="Distance"
        aria-valuemin={0}
        aria-valuemax={RELIABLE_MM / 10}
        aria-valuenow={Math.round((fraction * RELIABLE_MM) / 10)}
        aria-valuetext={text}
      >
        <div class={styles.fill} style={{ width: `${fraction * 100}%` }} />
      </div>
      <div class={styles.scale} aria-hidden="true">
        <span>0</span>
        <span>{RELIABLE_MM / 10} cm</span>
      </div>
      <p class={styles.note}>
        {mm !== null && mm > RELIABLE_MM
          ? 'Beyond the reliable range of 2 m.'
          : 'Soft or steeply angled surfaces may return no echo.'}
      </p>
    </>
  )
}
