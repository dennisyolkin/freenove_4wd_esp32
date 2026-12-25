import type { Servo } from '../../api/types'
import { Card } from '../../components/Card'
import { ResourceView } from '../../components/ResourceView'
import { Slider } from '../../components/Slider'
import type { Editable } from '../../state/editable'
import { useResource } from '../../state/resource'
import { panServo, tiltServo } from '../../state/servos'
import styles from './diagnostics.module.css'

/** Both servos were assembled at this angle; the car also moves them there when it starts. */
const CENTER_DEG = 90

function moveTo(servo: Editable<Servo>, angle: number): void {
  const current = servo.data.value
  if (current) void servo.change({ ...current, angle })
}

/** The two servos that turn the head. */
export function ServosCard() {
  return (
    <Card title="Servos">
      <ServoSlider label="Pan (left/right)" servo={panServo} />
      <ServoSlider label="Tilt (down/up)" servo={tiltServo} />
      <button
        type="button"
        onClick={() => {
          moveTo(panServo, CENTER_DEG)
          moveTo(tiltServo, CENTER_DEG)
        }}
      >
        Center
      </button>
      <p class={styles.footnote}>Shows the angle last sent: servos don't report their position.</p>
    </Card>
  )
}

function ServoSlider({ label, servo }: { label: string; servo: Editable<Servo> }) {
  useResource(servo)
  const error = servo.changeError.value
  return (
    <>
      <ResourceView resource={servo}>
        {({ angle, min, max }) => (
          <Slider
            label={label}
            unit="°"
            min={min}
            max={max}
            value={angle}
            onInput={(next) => moveTo(servo, next)}
          />
        )}
      </ResourceView>
      {error !== null && (
        <p class={styles.error} role="alert">
          {label}: {error}
        </p>
      )}
    </>
  )
}
