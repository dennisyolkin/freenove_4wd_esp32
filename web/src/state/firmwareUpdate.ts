import { signal, type ReadonlySignal } from '@preact/signals'
import { api, ApiError } from '../api/client'
import { readFirmwareImage, type FirmwareImage } from '../api/firmwareImage'
import { startStatusPolling, stopStatusPolling } from './status'
import { systemInfo } from './system'

/*
 * Installing a firmware file from this page. The state lives here, not in the card, so an update
 * goes on when another tab is opened.
 */

export type UpdateState =
  | { step: 'idle' }
  | { step: 'ready'; image: FirmwareImage }
  | { step: 'uploading'; image: FirmwareImage; sentBytes: number }
  | { step: 'checking'; image: FirmwareImage } // all sent, the car checks the signature
  | { step: 'restarting'; image: FirmwareImage }
  | { step: 'installed'; image: FirmwareImage }
  | { step: 'rolledBack'; image: FirmwareImage } // the car runs the previous version again
  | { step: 'noAnswer'; image: FirmwareImage }
  | { step: 'failed'; message: string }

const state = signal<UpdateState>({ step: 'idle' })
export const updateState: ReadonlySignal<UpdateState> = state

/** A restart takes ~5 s; two are needed if the new version crashes. */
const RESTART_TIMEOUT_MS = 60_000
const RETRY_MS = 1000

const wait = (ms: number) => new Promise((resolve) => setTimeout(resolve, ms))

function messageOf(cause: unknown): string {
  return cause instanceof Error ? cause.message : String(cause)
}

export async function chooseFirmware(file: File): Promise<void> {
  try {
    state.value = { step: 'ready', image: await readFirmwareImage(file) }
  } catch (cause) {
    state.value = { step: 'failed', message: messageOf(cause) }
  }
}

export function cancelUpdate(): void {
  if (state.value.step === 'ready') state.value = { step: 'idle' }
}

/**
 * Wait until the car answers again, and see which version runs. Reading the status is also what
 * makes the car keep the new version.
 */
async function waitForRestart(image: FirmwareImage): Promise<UpdateState> {
  const end = performance.now() + RESTART_TIMEOUT_MS
  while (performance.now() < end) {
    await wait(RETRY_MS)
    try {
      const { firmware } = await api.getSystem()
      if (firmware.build_id !== image.buildId) return { step: 'rolledBack', image }
      if ((await api.getStatus()).firmware.confirmed) return { step: 'installed', image }
    } catch {
      // Still restarting.
    }
  }
  return { step: 'noAnswer', image }
}

export async function installFirmware(): Promise<void> {
  if (state.value.step !== 'ready') return
  const { image } = state.value

  // The car answers nothing else meanwhile, so the page would report it as offline.
  stopStatusPolling()
  state.value = { step: 'uploading', image, sentBytes: 0 }
  try {
    await api.uploadFirmware(image.data, (sentBytes) => {
      state.value =
        sentBytes < image.data.byteLength
          ? { step: 'uploading', image, sentBytes }
          : { step: 'checking', image }
    })
    state.value = { step: 'restarting', image }
    state.value = await waitForRestart(image)
  } catch (cause) {
    // If the connection broke off after the last byte, the car may have installed it all the same.
    const refused = cause instanceof ApiError && cause.httpStatus !== undefined
    const unsure = !refused && state.value.step === 'checking'
    const outcome = unsure ? 'Check which version runs.' : 'The current version stays.'
    state.value = { step: 'failed', message: `${messageOf(cause)} ${outcome}` }
  } finally {
    startStatusPolling()
    void systemInfo.reload()
  }
}
