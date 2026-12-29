import type { ComponentChildren } from 'preact'
import { useRef } from 'preact/hooks'
import type { FirmwareImage } from '../../api/firmwareImage'
import { Card } from '../../components/Card'
import {
  cancelUpdate,
  chooseFirmware,
  installFirmware,
  updateState,
  type UpdateState,
} from '../../state/firmwareUpdate'
import { systemInfo } from '../../state/system'
import { formatBytes } from '../../utils/format'
import styles from './system.module.css'

/** Installs a .bin file from this device: choose, install, and see whether the new version runs. */
export function FirmwareUpdateCard() {
  return (
    <Card title="Firmware update">
      <Step state={updateState.value} />
    </Card>
  )
}

function Step({ state }: { state: UpdateState }) {
  switch (state.step) {
    case 'idle':
      return (
        <>
          <p class={styles.muted}>
            Installs <code>build/freenove_4wd_esp32.bin</code>, signed with this car's key.
          </p>
          <FileButton />
        </>
      )
    case 'ready':
      return <Ready image={state.image} />
    case 'uploading':
    case 'checking':
    case 'restarting':
      return <Progress state={state} />
    case 'installed':
      return (
        <Result text={<>Installed {state.image.version}.</>} class={styles.ok}>
          <p class={styles.muted}>This page still belongs to the previous version.</p>
          <button type="button" onClick={() => location.reload()}>
            Reload page
          </button>
        </Result>
      )
    case 'rolledBack':
      return (
        <Result
          text={<>{state.image.version} didn't start properly. The previous version runs again.</>}
          class={styles.problem}
        >
          <p class={styles.muted}>"Last crash" may say why.</p>
          <FileButton />
        </Result>
      )
    case 'noAnswer':
      return (
        <Result
          text={<>The car doesn't answer since {state.image.version} was installed.</>}
          class={styles.problem}
        >
          <p class={styles.muted}>
            If nothing can reach it, it returns to the previous version within 5 minutes.
          </p>
          <FileButton />
        </Result>
      )
    case 'failed':
      return (
        <Result text={state.message} class={styles.problem}>
          <FileButton />
        </Result>
      )
  }
}

/** A normal button that opens the file dialog; the browser's own file field can't be styled. */
function FileButton({ label = 'Choose file…' }: { label?: string }) {
  const input = useRef<HTMLInputElement>(null)

  function onChange() {
    const field = input.current
    const file = field?.files?.[0]
    if (!file) return
    void chooseFirmware(file)
    field.value = '' // else choosing the same file again, after a new build, would go unnoticed
  }

  return (
    <>
      <input ref={input} type="file" hidden onChange={onChange} />
      <button type="button" onClick={() => input.current?.click()}>
        {label}
      </button>
    </>
  )
}

function Ready({ image }: { image: FirmwareImage }) {
  const running = systemInfo.data.value?.firmware
  const alreadyRunning = running?.build_id === image.buildId
  return (
    <>
      <p>
        <span class={styles.mono}>{image.version}</span>
        {alreadyRunning ? (
          ' is already running.'
        ) : (
          <>
            {' '}
            replaces <span class={styles.mono}>{running?.version ?? 'the running version'}</span>.
          </>
        )}
      </p>
      {!alreadyRunning && (
        <p class={styles.muted}>
          Takes about half a minute. The wheels stop, and the car can't be used meanwhile.
        </p>
      )}
      <div class={styles.buttons}>
        {alreadyRunning ? (
          <FileButton label="Choose another file…" />
        ) : (
          <button type="button" class={styles.primary} onClick={() => void installFirmware()}>
            Install
          </button>
        )}
        <button type="button" onClick={cancelUpdate}>
          Cancel
        </button>
      </div>
    </>
  )
}

type Running = Extract<UpdateState, { step: 'uploading' | 'checking' | 'restarting' }>

const PROGRESS_TEXT: Record<Running['step'], string> = {
  uploading: 'Uploading',
  checking: 'Checking the signature…',
  restarting: 'Restarting…',
}

function Progress({ state }: { state: Running }) {
  const total = state.image.data.byteLength
  const sent = state.step === 'uploading' ? state.sentBytes : total
  return (
    <>
      <p class={styles.mono}>{state.image.version}</p>
      <div class={styles.progress}>
        <div class={styles.progressText}>
          <span role="status">{PROGRESS_TEXT[state.step]}</span>
          <span>
            {formatBytes(sent)} of {formatBytes(total)}
          </span>
        </div>
        <progress value={sent} max={total} aria-label="Upload" />
      </div>
      <p class={styles.muted}>Keep this page open.</p>
    </>
  )
}

interface ResultProps {
  text: ComponentChildren
  class: string
  children: ComponentChildren
}

function Result({ text, class: className, children }: ResultProps) {
  return (
    <>
      <p class={className} role="alert">
        {text}
      </p>
      {children}
    </>
  )
}
