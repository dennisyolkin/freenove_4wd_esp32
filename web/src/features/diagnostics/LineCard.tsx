import { Card } from '../../components/Card'
import { lineSensor } from '../../state/sensors'
import { SensorView } from './SensorView'
import styles from './diagnostics.module.css'

/** The three infrared line sensors under the front of the car. */
export function LineCard() {
  return (
    <Card title="Line sensor">
      <SensorView sensor={lineSensor}>
        {({ left, middle, right }) => (
          <>
            <div class={styles.lineSensors}>
              <LineSpot label="Left" dark={left} />
              <LineSpot label="Middle" dark={middle} />
              <LineSpot label="Right" dark={right} />
            </div>
            <p class={styles.note}>
              {left && middle && right
                ? 'All dark: a wide dark area, or no surface (car lifted).'
                : 'Seen from behind the car.'}
            </p>
          </>
        )}
      </SensorView>
    </Card>
  )
}

function LineSpot({ label, dark }: { label: string; dark: boolean }) {
  return (
    <div class={`${styles.lineSpot} ${dark ? styles.dark : ''}`}>
      <span>{label}</span>
      <strong>{dark ? 'Dark' : 'Light'}</strong>
    </div>
  )
}
