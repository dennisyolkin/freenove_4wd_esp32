import { useSignalEffect } from '@preact/signals'
import { useEffect, useRef } from 'preact/hooks'
import { Card } from '../../components/Card'
import {
  cameraError,
  cameraFps,
  cameraPicture,
  cameraState,
  startStream,
  stopStream,
  takeSnapshot,
  type CameraPicture,
  type CameraState,
} from '../../state/camera'
import styles from './diagnostics.module.css'

const STATE_TEXT: Record<CameraState, string> = {
  empty: 'No picture yet',
  capturing: 'Taking a snapshot…',
  snapshot: 'Snapshot',
  starting: 'Starting…',
  live: 'Live',
  stalled: 'Stream stalled: no pictures arriving',
  paused: 'Paused',
  stopped: 'Stopped',
  takenOver: 'Another viewer took over the stream',
  failed: 'No picture',
}

/** In these states the picture is what the camera sees, not a leftover. */
const CURRENT: CameraState[] = ['live', 'snapshot']
const STREAMING: CameraState[] = ['starting', 'live', 'stalled', 'paused']

/** Snapshot or live stream from the camera on the head. */
export function CameraCard() {
  useEffect(() => stopStream, []) // leaving the tab ends the stream
  const state = cameraState.value
  const picture = cameraPicture.value
  const streaming = STREAMING.includes(state)
  return (
    <Card title="Camera">
      <div class={`${styles.camera} ${CURRENT.includes(state) ? '' : styles.oldPicture}`}>
        {picture && <PictureCanvas />}
      </div>
      <p class={styles.detail} role="status">
        {STATE_TEXT[state]}
      </p>
      {cameraError.value !== null && (
        <p class={styles.error} role="alert">
          Camera: {cameraError.value}
        </p>
      )}
      <div class={styles.buttons}>
        <button
          type="button"
          disabled={streaming || state === 'capturing'}
          onClick={() => void takeSnapshot()}
        >
          Take snapshot
        </button>
        <button type="button" onClick={streaming ? stopStream : startStream}>
          {streaming ? 'Stop stream' : 'Start stream'}
        </button>
      </div>
      <p class={styles.note}>
        {picture ? describe(picture, cameraFps.value) : 'The first picture takes about a second.'}
      </p>
    </Card>
  )
}

function describe({ bitmap, bytes }: CameraPicture, fps: number | null): string {
  const size = `${bitmap.height} × ${bitmap.width}, ${Math.round(bytes / 1024)} KB`
  return fps === null ? size : `${size}, ${fps.toFixed(1)} pictures per second`
}

/** Draws the latest picture, turned 90° clockwise: the camera is mounted sideways. */
function PictureCanvas() {
  const ref = useRef<HTMLCanvasElement>(null)
  useSignalEffect(() => {
    const bitmap = cameraPicture.value?.bitmap
    const canvas = ref.current
    const context = canvas?.getContext('2d')
    if (!bitmap || !canvas || !context) return
    canvas.width = bitmap.height // also clears the canvas and resets the rotation
    canvas.height = bitmap.width
    context.translate(canvas.width, 0)
    context.rotate(Math.PI / 2)
    context.drawImage(bitmap, 0, 0)
  })
  return <canvas ref={ref} role="img" aria-label="Camera picture" />
}
