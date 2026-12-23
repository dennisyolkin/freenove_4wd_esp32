import type { IrKey } from '../../api/types'
import { Card } from '../../components/Card'
import { irRemote } from '../../state/sensors'
import { formatDuration } from '../../utils/format'
import { SensorView } from './SensorView'
import styles from './diagnostics.module.css'

/** Firmware key names whose button shows a symbol; the others are just capitalized. */
const KEY_LABELS: Record<string, string> = {
  plus: '+',
  minus: '–',
  back: '↶ Back',
  prev: '⏮ Previous',
  play: '▶ Play',
  next: '⏭ Next',
}

/** A held key sends a signal every ~108 ms, so a younger one means it is (almost) still pressed. */
const PRESSED_WITHIN_MS = 250

/** Last key received from the infrared remote. */
export function IrCard() {
  return (
    <Card title="IR remote">
      <SensorView sensor={irRemote}>
        {({ last, presses }) =>
          last === null ? (
            <>
              <p class={styles.value}>No key yet</p>
              <p class={styles.note}>Point the remote at the car and press a key.</p>
            </>
          ) : (
            <>
              <p class={styles.value}>{keyLabel(last)}</p>
              <p class={styles.detail}>{describeAge(last.age_ms)}</p>
              <p class={styles.note}>
                Address {hex(last.address)}, command {hex(last.command)}. {presses}{' '}
                {presses === 1 ? 'press' : 'presses'} since the car started.
              </p>
            </>
          )
        }
      </SensorView>
    </Card>
  )
}

function keyLabel({ key }: IrKey): string {
  if (key === null) return 'Unknown key'
  return KEY_LABELS[key] ?? key.charAt(0).toUpperCase() + key.slice(1)
}

function describeAge(ageMs: number): string {
  if (ageMs < PRESSED_WITHIN_MS) return 'Pressed now'
  if (ageMs < 1000) return 'Just now'
  return `${formatDuration(ageMs / 1000)} ago`
}

/** 64 -> "0x40" */
function hex(value: number): string {
  return `0x${value.toString(16).toUpperCase().padStart(2, '0')}`
}
