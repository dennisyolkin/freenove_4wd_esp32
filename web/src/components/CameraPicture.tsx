import { useSignalEffect } from '@preact/signals'
import { useRef } from 'preact/hooks'
import { cameraPicture, cameraState, type CameraState } from '../state/camera'
import styles from './CameraPicture.module.css'

const STATE_TEXT: Record<CameraState, string> = {
  empty: 'No picture yet',
  capturing: 'Taking a snapshot…',
  snapshot: 'Snapshot',
  starting: 'Starting video…',
  live: 'Live',
  stalled: 'Video stalled: no pictures arriving',
  paused: 'Paused',
  stopped: 'Stopped',
  takenOver: 'Another viewer took over the video',
  failed: 'No video',
}

/** In these states the picture is what the camera sees, not a leftover. */
const CURRENT: CameraState[] = ['live', 'snapshot']
/** The driver must notice these. */
const PROBLEMS: CameraState[] = ['stalled', 'takenOver', 'failed']

/** The latest camera picture and its state; dimmed when it no longer shows what the camera sees. */
export function CameraPicture() {
  const state = cameraState.value
  return (
    <div class={styles.frame}>
      <div class={`${styles.picture} ${CURRENT.includes(state) ? '' : styles.old}`}>
        {cameraPicture.value && <PictureCanvas />}
      </div>
      <p class={`${styles.state} ${PROBLEMS.includes(state) ? styles.problem : ''}`} role="status">
        {STATE_TEXT[state]}
      </p>
    </div>
  )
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
