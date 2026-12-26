import { useEffect } from 'preact/hooks'
import { Card } from '../../components/Card'
import { Joystick } from '../../components/Joystick'
import { Slider } from '../../components/Slider'
import {
  driveDelayMs,
  driveError,
  driveSpeeds,
  driveState,
  letGo,
  SPEED_LIMIT,
  speedLimit,
  startDriving,
  steer,
  stopDriving,
  type DriveState,
} from '../../state/drive'
import { status } from '../../state/status'
import { listenToDriveKeys } from './driveKeys'
import styles from './drive.module.css'

const STATE_TEXT: Record<DriveState, string> = {
  off: 'Not connected',
  connecting: 'Connecting…',
  ready: 'Ready to drive',
  takenOver: 'Another device is driving',
}

/** Drives the car while the joystick or a key is held. */
export function DriveTab() {
  useEffect(() => {
    startDriving()
    const stopListening = listenToDriveKeys()
    return () => {
      stopListening()
      stopDriving()
    }
  }, [])
  const state = driveState.value
  return (
    <div class={styles.tab}>
      <Card title="Drive">
        <p class={styles.state} role="status">
          {STATE_TEXT[state]}
        </p>
        {state === 'takenOver' && (
          <button type="button" class={styles.takeBack} onClick={startDriving}>
            Take back control
          </button>
        )}
        <Joystick
          label="Joystick: up drives forward, left and right turn. On a keyboard, use W, A, S, D."
          disabled={state !== 'ready'}
          // A new grab can't be left over from before an interruption, so it may drive again, even
          // if a key is still held from then.
          onGrab={letGo}
          onMove={({ x, y }) => steer({ throttle: y, turn: x })}
          onRelease={letGo}
        />
        <Readings />
        <Slider
          label="Speed limit"
          unit="%"
          min={SPEED_LIMIT.min}
          max={SPEED_LIMIT.max}
          step={SPEED_LIMIT.step}
          value={speedLimit.value}
          onInput={(limit) => (speedLimit.value = limit)}
        />
        {driveError.value !== null && (
          <p class={styles.error} role="alert">
            Driving: {driveError.value}
          </p>
        )}
        <p class={styles.note}>
          {status.value?.battery?.present === false
            ? 'The motors need the battery: switch it on.'
            : 'Hold the joystick, W A S D or the arrow keys. Letting go stops the car, and so does Esc.'}
        </p>
      </Card>
    </div>
  )
}

/** What the car answered last. A component of its own, since it changes 10 times per second. */
function Readings() {
  const { left, right } = driveSpeeds.value
  const delay = driveDelayMs.value
  return (
    <dl class={styles.readings}>
      <div>
        <dt>Left wheels</dt>
        <dd>{left}%</dd>
      </div>
      <div>
        <dt>Right wheels</dt>
        <dd>{right}%</dd>
      </div>
      <div>
        <dt>Answer time</dt>
        <dd>{delay === null ? '–' : `${delay} ms`}</dd>
      </div>
    </dl>
  )
}
