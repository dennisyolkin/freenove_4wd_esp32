import { batch, signal, type ReadonlySignal } from '@preact/signals'
import { api } from '../api/client'

/* The camera picture: single snapshots, or a live stream while someone is looking. */

export type CameraState =
  | 'empty' // nothing requested yet
  | 'capturing' // waiting for a snapshot
  | 'snapshot'
  | 'starting' // stream requested, no picture yet
  | 'live'
  | 'stalled' // stream open, but no pictures are arriving
  | 'paused' // the page is hidden; resumes by itself
  | 'stopped'
  | 'takenOver' // another viewer opened the stream
  | 'failed'

export interface CameraPicture {
  /** As it comes from the camera, which is mounted sideways. */
  bitmap: ImageBitmap
  bytes: number
}

const state = signal<CameraState>('empty')
const picture = signal<CameraPicture | null>(null)
const fps = signal<number | null>(null)
const error = signal<string | null>(null)

export const cameraState: ReadonlySignal<CameraState> = state
export const cameraPicture: ReadonlySignal<CameraPicture | null> = picture
/** Pictures per second as they arrive here; null when not live. */
export const cameraFps: ReadonlySignal<number | null> = fps
export const cameraError: ReadonlySignal<string | null> = error

/** The stream normally delivers ~9 pictures per second, and the first after ~1 s. */
const STALLED_AFTER_MS = 3000
/** Average the rate over this long. */
const FPS_WINDOW_MS = 2000

/** The open stream; null when there is none. */
let connection: AbortController | null = null

/** Decode and show a JPEG. A damaged one is skipped: the next picture comes soon. */
async function show(jpeg: Blob, isCurrent: () => boolean): Promise<boolean> {
  const bitmap = await createImageBitmap(jpeg).catch(() => null)
  if (!bitmap) return false
  if (!isCurrent()) {
    bitmap.close()
    return false
  }
  const previous = picture.value
  picture.value = { bitmap, bytes: jpeg.size }
  previous?.bitmap.close() // frees its memory now instead of at some later garbage collection
  return true
}

function fail(cause: unknown): void {
  state.value = 'failed'
  error.value = cause instanceof Error ? cause.message : String(cause)
}

export async function takeSnapshot(): Promise<void> {
  if (connection || state.value === 'capturing') return
  batch(() => {
    state.value = 'capturing'
    error.value = null
  })
  // Starting the stream meanwhile replaces the snapshot.
  const isCurrent = () => state.value === 'capturing'
  try {
    const shown = await show(await api.getCameraSnapshot(), isCurrent)
    if (!isCurrent()) return
    if (shown) state.value = 'snapshot'
    else fail('the picture is damaged, try again')
  } catch (cause) {
    if (isCurrent()) fail(cause)
  }
}

/** Show live pictures until stopStream(). Ends another viewer's stream. */
export function startStream(): void {
  if (connection) return
  document.addEventListener('visibilitychange', onVisibilityChange)
  void receive()
}

export function stopStream(): void {
  if (!connection && state.value !== 'paused') return
  disconnect('stopped')
  document.removeEventListener('visibilitychange', onVisibilityChange)
}

/** Nobody is looking at a hidden page: save the car's Wi-Fi and power until it is shown again. */
function onVisibilityChange(): void {
  if (document.visibilityState === 'hidden') {
    if (connection) disconnect('paused')
  } else if (state.value === 'paused') {
    void receive()
  }
}

function disconnect(next: CameraState): void {
  connection?.abort()
  connection = null
  batch(() => {
    state.value = next
    fps.value = null
  })
}

async function receive(): Promise<void> {
  const own = new AbortController()
  connection = own
  const isCurrent = () => connection === own
  batch(() => {
    state.value = 'starting'
    error.value = null
  })

  let stallTimer: ReturnType<typeof setTimeout> | undefined
  const expectPicture = () => {
    clearTimeout(stallTimer)
    stallTimer = setTimeout(() => {
      batch(() => {
        state.value = 'stalled'
        fps.value = null
      })
    }, STALLED_AFTER_MS)
  }

  let arrivals: number[] = []
  let failure: unknown = null
  expectPicture()
  try {
    for await (const jpeg of api.streamCamera(own.signal)) {
      if (!(await show(jpeg, isCurrent))) {
        if (isCurrent()) continue
        break
      }
      expectPicture()
      const now = performance.now()
      arrivals = [...arrivals.filter((t) => now - t < FPS_WINDOW_MS), now]
      batch(() => {
        state.value = 'live'
        fps.value =
          arrivals.length > 1 ? ((arrivals.length - 1) * 1000) / (now - arrivals[0]) : null
      })
    }
  } catch (cause) {
    failure = cause
  } finally {
    clearTimeout(stallTimer)
  }
  if (!isCurrent()) return // stopped or paused from here

  // The car ended the stream, or the connection broke. Don't reconnect by itself: two open
  // pages would keep taking the stream from each other.
  disconnect('failed')
  document.removeEventListener('visibilitychange', onVisibilityChange)
  if (failure !== null) fail(failure)
  else await explainEnd()
}

/** The car ends a stream for a new viewer or after a camera error; ask which one it was. */
async function explainEnd(): Promise<void> {
  const info = await api.getCamera().catch(() => null)
  if (state.value !== 'failed') return // something new was started meanwhile
  if (info?.streaming) state.value = 'takenOver'
  else fail('the car ended the stream')
}
