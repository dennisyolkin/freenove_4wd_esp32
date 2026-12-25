import type { Servo, ServoName } from '../../api/types'
import { Card } from '../../components/Card'
import { ResourceView } from '../../components/ResourceView'
import { Slider } from '../../components/Slider'
import { useResource } from '../../state/resource'
import { moveServo, servoError, servosState, servoTargets } from '../../state/servos'
import styles from './diagnostics.module.css'

const LABELS: Record<ServoName, string> = {
  pan: 'Pan (left/right)',
  tilt: 'Tilt (down/up)',
}

/** Both servos were assembled at this angle; the car also moves them there when it starts. */
const CENTER_DEG = 90

/** The two servos that turn the head. */
export function ServosCard() {
  useResource(servosState)
  return (
    <Card title="Servos">
      <ResourceView resource={servosState}>
        {({ servos }) => (
          <>
            {servos.map((servo) => (
              <ServoSlider key={servo.name} servo={servo} />
            ))}
            <button
              type="button"
              onClick={() => servos.forEach(({ name }) => void moveServo(name, CENTER_DEG))}
            >
              Center
            </button>
          </>
        )}
      </ResourceView>
      {servoError.value !== null && (
        <p class={styles.error} role="alert">
          Servos: {servoError.value}
        </p>
      )}
      <p class={styles.footnote}>Shows the angle last sent: servos don't report their position.</p>
    </Card>
  )
}

function ServoSlider({ servo: { name, angle, min, max } }: { servo: Servo }) {
  return (
    <Slider
      label={LABELS[name]}
      unit="°"
      min={min}
      max={max}
      value={servoTargets.value[name] ?? angle}
      onInput={(next) => void moveServo(name, next)}
    />
  )
}
