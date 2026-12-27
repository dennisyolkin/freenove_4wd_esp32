import { cameraState, startStream, stopStream } from './camera'
import { endLights, forgetLights, restoreLights } from './lights'
import { driveState, startDriving, stopDriving, type DriveState } from './drive'

/*
 * Driving with live video: starts and ends both together. Otherwise they are independent, so the
 * car can still be driven when only the video fails.
 */

let stopWatching: (() => void) | undefined

/** Take control of the car and its camera from whoever has them now. */
export function startSession(): void {
  stopSession()
  startDriving()
  startStream()
  let previous: DriveState = driveState.value
  let wasReady = false
  // subscribe(): call this for every change of the signal, outside of any component.
  stopWatching = driveState.subscribe((state) => {
    if (state === 'ready' && previous === 'connecting') {
      if (wasReady) {
        restartVideoAfterBreak()
        restoreLights()
      }
      wasReady = true
    }
    if (state === 'takenOver') {
      stopStream()
      forgetLights()
    }
    previous = state
  })
}

export function stopSession(): void {
  stopWatching?.()
  stopWatching = undefined
  stopDriving()
  stopStream()
  endLights()
}

/** Start the video again, also when it is still waiting for pictures on a dead connection. */
export function restartVideo(): void {
  stopStream()
  startStream()
}

/** The connection broke and is back; the video's own connection is most likely dead too. */
function restartVideoAfterBreak(): void {
  // Leave it to the other viewer, and to the page being shown again.
  if (cameraState.value !== 'takenOver' && cameraState.value !== 'paused') restartVideo()
}
