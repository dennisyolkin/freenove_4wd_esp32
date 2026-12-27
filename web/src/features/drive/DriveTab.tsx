import { useEffect } from 'preact/hooks'
import type { BatteryState, HeadAngles } from '../../api/types'
import { CameraPicture } from '../../components/CameraPicture'
import { Card } from '../../components/Card'
import { HoldButton } from '../../components/HoldButton'
import { Joystick } from '../../components/Joystick'
import { Slider } from '../../components/Slider'
import { TapButton } from '../../components/TapButton'
import { cameraError, cameraState, type CameraState } from '../../state/camera'
import {
  driveDelayMs,
  driveDistance,
  driveError,
  driveState,
  hornOn,
  letGo,
  letGoOfHead,
  letGoOfHorn,
  soundHorn,
  SPEED_LIMIT,
  speedLimit,
  steer,
  turnHead,
  type DriveState,
} from '../../state/drive'
import { restartVideo, startSession, stopSession } from '../../state/driveSession'
import { headAngles, lookAhead } from '../../state/head'
import { lightsError, lightsOn, toggleLights } from '../../state/lights'
import { CENTER_DEG } from '../../state/servos'
import { batteryState, status } from '../../state/status'
import { listenToDriveKeys } from './driveKeys'
import styles from './drive.module.css'

/** While connected, the battery decides whether the car can drive. */
const READY_TEXT: Record<BatteryState, string> = {
  ok: 'Ready to drive',
  low: 'Battery low: charge soon',
  empty: 'Battery empty: motors blocked',
}

const STATE_TEXT: Record<Exclude<DriveState, 'ready'>, string> = {
  off: 'Not connected',
  connecting: 'Connecting…',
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
          The right joystick or the arrow keys drive, the left joystick or W A S D turns the camera.
          Letting go stops the car, and so does Esc. H sounds the horn, L switches the lights.
        </p>
        <button type="button" class={styles.startButton} onClick={startSession}>
          Start driving
        </button>
        <p class={styles.note}>
          {status.value?.battery?.present === false
            ? 'The motors need the battery: switch it on.'
            : batteryState.value === 'empty'
              ? 'The motors are blocked until the battery is charged. The camera still works.'
              : 'Takes over if another device is driving or watching the video.'}
        </p>
      </Card>
    </div>
  )
}

function Cockpit() {
  useEffect(listenToDriveKeys, [])
  const state = driveState.value
  const ready = state === 'ready'
  const battery = batteryState.value
  const batteryClass = !ready || battery === 'ok' ? '' : styles[battery]
  return (
    <div class={styles.cockpit}>
      <div class={styles.video}>
        <CameraPicture />
        <div class={styles.overlay}>
          <Distance />
          <HeadDirection />
        </div>
        {state !== 'takenOver' && VIDEO_ENDED.includes(cameraState.value) && (
          <button type="button" class={styles.restart} onClick={restartVideo}>
            Restart video
          </button>
        )}
      </div>
      <div class={styles.status}>
        <p class={`${styles.state} ${batteryClass}`} role="status">
          {ready ? READY_TEXT[battery] : STATE_TEXT[state]}
        </p>
        <AnswerTime />
        {/* With an empty battery the line above says why the car refuses to drive. */}
        {battery !== 'empty' && <ErrorText name="Driving" text={driveError.value} />}
        <ErrorText name="Video" text={cameraError.value} />
        <ErrorText name="Lights" text={lightsError.value} />
      </div>
      <div class={styles.speed} onPointerDown={giveUpFocusAfterDrag}>
        <Slider
          label="Speed limit"
          unit="%"
          min={SPEED_LIMIT.min}
          max={SPEED_LIMIT.max}
          step={SPEED_LIMIT.step}
          value={speedLimit.value}
          onInput={(limit) => (speedLimit.value = limit)}
        />
      </div>
      <TapButton class={styles.look} disabled={!ready} onTap={lookAhead}>
        Look ahead
      </TapButton>
      <HoldButton
        label="Horn"
        class={styles.horn}
        active={hornOn.value}
        anyFinger
        onPress={soundHorn}
        onRelease={letGoOfHorn}
      >
        Horn
      </HoldButton>
      <TapButton
        class={`${styles.lights} ${lightsOn.value ? styles.lightsOn : ''}`}
        disabled={!ready}
        pressed={lightsOn.value}
        onTap={toggleLights}
      >
        Lights
      </TapButton>
      {state === 'takenOver' ? (
        <button type="button" class={styles.stop} onClick={startSession}>
          Take back control
        </button>
      ) : (
        <button type="button" class={styles.stop} onClick={stopSession}>
          Stop driving
        </button>
      )}
      {/* onGrab: a new grab can't be left over from before an interruption, so it may act again,
          even if a key is still held from then. */}
      <div class={styles.headStick}>
        <Joystick
          name="Head"
          label="Head joystick: turns the camera. On a keyboard, use W, A, S, D."
          disabled={!ready}
          onGrab={letGoOfHead}
          onMove={({ x, y }) => turnHead({ pan: x, tilt: y })}
          onRelease={letGoOfHead}
        />
      </div>
      <div class={styles.driveStick}>
        <Joystick
          name="Drive"
          label="Drive joystick: up drives forward, left and right turn. On a keyboard, use the arrow keys."
          disabled={!ready}
          onGrab={letGo}
          onMove={({ x, y }) => steer({ throttle: y, turn: x })}
          onRelease={letGo}
        />
      </div>
    </div>
  )
}

/** A slider keeps the keyboard focus after a drag, and would then take the arrow keys that drive. */
function giveUpFocusAfterDrag(): void {
  const done = () => {
    if (document.activeElement instanceof HTMLInputElement) document.activeElement.blur()
  }
  window.addEventListener('pointerup', done, { once: true })
}

/** Colors of the distance; the sensor can't tell how far the car needs to stop, so just a hint. */
const CLOSE_MM = 500
const VERY_CLOSE_MM = 200

/** Distance to whatever the head points at. */
function Distance() {
  const mm = driveDistance.value
  if (mm === undefined) return null
  if (mm === null) return <p class={styles.label}>No echo</p>
  const color = mm < VERY_CLOSE_MM ? styles.veryClose : mm < CLOSE_MM ? styles.close : ''
  return <p class={`${styles.label} ${styles.distance} ${color}`}>{Math.round(mm / 10)} cm</p>
}

/** Which way the head points, as seen from the car: in the picture alone "forward" is a guess. */
function HeadDirection() {
  const angles = headAngles.value
  return angles && <p class={styles.label}>{describeDirection(angles)}</p>
}

function describeDirection({ pan, tilt }: HeadAngles): string {
  const right = pan - CENTER_DEG
  const up = tilt - CENTER_DEG
  const parts = []
  if (right !== 0) parts.push(`${Math.abs(right)}° ${right > 0 ? 'right' : 'left'}`)
  if (up !== 0) parts.push(`${Math.abs(up)}° ${up > 0 ? 'up' : 'down'}`)
  return `Head ${parts.join(', ') || 'straight ahead'}`
}

function ErrorText({ name, text }: { name: string; text: string | null }) {
  if (text === null) return null
  return (
    <p class={styles.error} role="alert">
      {name}: {text}
    </p>
  )
}

/** How long the car takes to answer. A component of its own, since it changes with every answer. */
function AnswerTime() {
  const delay = driveDelayMs.value
  return <p class={styles.answer}>Answer {delay === null ? '–' : `${delay} ms`}</p>
}
