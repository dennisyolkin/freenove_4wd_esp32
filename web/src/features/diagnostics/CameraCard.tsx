import { useEffect } from 'preact/hooks'
import { CameraPicture } from '../../components/CameraPicture'
import { Card } from '../../components/Card'
import {
  cameraError,
  cameraFps,
  cameraPicture,
  cameraState,
  startStream,
  stopStream,
  takeSnapshot,
  type CameraImage,
  type CameraState,
} from '../../state/camera'
import styles from './diagnostics.module.css'

const STREAMING: CameraState[] = ['starting', 'live', 'stalled', 'paused']

/** Snapshot or live stream from the camera on the head. */
export function CameraCard() {
  useEffect(() => stopStream, []) // leaving the tab ends the stream
  const state = cameraState.value
  const picture = cameraPicture.value
  const streaming = STREAMING.includes(state)
  return (
    <Card title="Camera">
      <div class={styles.camera}>
        <CameraPicture />
      </div>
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

function describe({ bitmap, bytes }: CameraImage, fps: number | null): string {
  const size = `${bitmap.height} × ${bitmap.width}, ${Math.round(bytes / 1024)} KB`
  return fps === null ? size : `${size}, ${fps.toFixed(1)} pictures per second`
}
