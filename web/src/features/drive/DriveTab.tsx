import { useEffect } from 'preact/hooks'
import { CameraPicture } from '../../components/CameraPicture'
import { Card } from '../../components/Card'
import { Joystick } from '../../components/Joystick'
import { Slider } from '../../components/Slider'
import { cameraError, cameraState, type CameraState } from '../../state/camera'
import {
  driveDelayMs,
  driveError,
  driveSpeeds,
  driveState,
  letGo,
  SPEED_LIMIT,
  speedLimit,
  steer,
  type DriveState,
} from '../../state/drive'
import { restartVideo, startSession, stopSession } from '../../state/driveSession'
import { status } from '../../state/status'
import { listenToDriveKeys } from './driveKeys'
import styles from './drive.module.css'

const STATE_TEXT: Record<DriveState, string> = {
  off: 'Not connected',
  connecting: 'Connecting…',
  ready: 'Ready to drive',
  takenOver: 'Another device is driving',
}

/** In these states the video doesn't come back by itself. */
const VIDEO_ENDED: CameraState[] = ['stalled', 'takenOver', 'failed']

/** Live video and driving, once started: opening the page must not interrupt another driver. */
export function DriveTab() {
  useEffect(() => stopSession, []) // leaving the tab stops the car
  return driveState.value === 'off' ? <StartCard /> : <Cockpit />
}

function StartCard() {
  return (
    <div class={styles.start}>
      <Card title="Drive">
        <p>
          Hold the joystick, W A S D or the arrow keys to drive. Letting go stops the car, and so
          does Esc.
        </p>
        <button type="button" class={styles.startButton} onClick={startSession}>
          Start driving
        </button>
        <p class={styles.note}>
          {status.value?.battery?.present === false
            ? 'The motors need the battery: switch it on.'
            : 'Takes over if another device is driving or watching the video.'}
        </p>
      </Card>
    </div>
  )
}

function Cockpit() {
  useEffect(listenToDriveKeys, [])
  const state = driveState.value
  return (
    <div class={styles.cockpit}>
      <div class={styles.video}>
        <CameraPicture />
        {state !== 'takenOver' && VIDEO_ENDED.includes(cameraState.value) && (
          <button type="button" class={styles.restart} onClick={restartVideo}>
            Restart video
          </button>
        )}
      </div>
      <div class={styles.info}>
        <p class={styles.state} role="status">
          {STATE_TEXT[state]}
        </p>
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
        {state === 'takenOver' ? (
          <button type="button" onClick={startSession}>
            Take back control
          </button>
        ) : (
          <button type="button" onClick={stopSession}>
            Stop driving
          </button>
        )}
        <ErrorText name="Driving" text={driveError.value} />
        <ErrorText name="Video" text={cameraError.value} />
      </div>
      <div class={styles.stick}>
        <Joystick
          label="Joystick: up drives forward, left and right turn. On a keyboard, use W, A, S, D."
          disabled={state !== 'ready'}
          // A new grab can't be left over from before an interruption, so it may drive again, even
          // if a key is still held from then.
          onGrab={letGo}
          onMove={({ x, y }) => steer({ throttle: y, turn: x })}
          onRelease={letGo}
        />
      </div>
    </div>
  )
}

function ErrorText({ name, text }: { name: string; text: string | null }) {
  if (text === null) return null
  return (
    <p class={styles.error} role="alert">
      {name}: {text}
    </p>
  )
}

/** What the car answered last. A component of its own, since it changes 10 times per second. */
function Readings() {
  const { left, right } = driveSpeeds.value
  const delay = driveDelayMs.value
  return (
    <dl class={styles.readings}>
      <dt>Left</dt>
      <dd>{left}%</dd>
      <dt>Right</dt>
      <dd>{right}%</dd>
      <dt>Answer</dt>
      <dd>{delay === null ? '–' : `${delay} ms`}</dd>
    </dl>
  )
}
