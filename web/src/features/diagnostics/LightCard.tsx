import { Card } from '../../components/Card'
import { lightSensor } from '../../state/sensors'
import { SensorView } from './SensorView'
import styles from './diagnostics.module.css'

/**
 * Up to this balance (of 100) both sides count as equally bright: the two photoresistors aren't
 * identical (about -11 in even light), while a phone torch from one side gives about 40.
 */
const EVEN_WITHIN = 20

/** The two photoresistors on the head: which side is brighter, not how bright the room is. */
export function LightCard() {
  return (
    <Card title="Light">
      <SensorView sensor={lightSensor}>
        {({ balance, voltage_mv }) => (
          <>
            <p class={styles.value}>{describe(balance)}</p>
            <div
              class={styles.track}
              role="meter"
              aria-label="Light balance"
              aria-valuemin={-100}
              aria-valuemax={100}
              aria-valuenow={balance}
              aria-valuetext={describe(balance)}
            >
              <div
                class={styles.evenZone}
                style={{ left: `${position(-EVEN_WITHIN)}%`, width: `${EVEN_WITHIN}%` }}
              />
              <div class={styles.marker} style={{ left: `${position(balance)}%` }} />
            </div>
            <div class={styles.scale} aria-hidden="true">
              <span>Left</span>
              <span>Right</span>
            </div>
            <p class={styles.note}>
              Balance {balance}, {voltage_mv} mV. Compares the two sides, seen from behind the car;
              it can't tell how bright the room is.
            </p>
          </>
        )}
      </SensorView>
    </Card>
  )
}

function describe(balance: number): string {
  if (Math.abs(balance) <= EVEN_WITHIN) return 'About even'
  return balance < 0 ? 'Brighter on the left' : 'Brighter on the right'
}

/** -100..100 -> 0..100 % of the scale's width */
function position(balance: number): number {
  return (balance + 100) / 2
}
