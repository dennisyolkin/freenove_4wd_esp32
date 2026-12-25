import { useSignal } from '@preact/signals'
import { api } from '../../api/client'
import type { BuzzerNote } from '../../api/types'
import { Card } from '../../components/Card'
import styles from './diagnostics.module.css'

const BEEP_MS = 300
const NOTE_MS = 250

interface Sound {
  name: string
  notes: BuzzerNote[]
}

const SOUNDS: Sound[] = [
  { name: 'Low', notes: [[500, BEEP_MS]] },
  { name: 'Mid', notes: [[1000, BEEP_MS]] },
  { name: 'High', notes: [[2000, BEEP_MS]] },
  // C major up and down: C5 E5 G5 C6 G5 E5 C5, in Hz
  {
    name: 'Melody',
    notes: [523, 659, 784, 1047, 784, 659, 523].map((hz) => [hz, NOTE_MS]),
  },
]

/** Plays test sounds. The car plays them in the background; a new one replaces the current one. */
export function BuzzerCard() {
  const error = useSignal<string | null>(null)

  async function play({ notes }: Sound): Promise<void> {
    error.value = null
    try {
      await api.playBuzzer(notes)
    } catch (cause) {
      error.value = cause instanceof Error ? cause.message : String(cause)
    }
  }

  return (
    <Card title="Buzzer">
      <div class={styles.buttons}>
        {SOUNDS.map((sound) => (
          <button key={sound.name} type="button" onClick={() => void play(sound)}>
            {sound.name}
          </button>
        ))}
      </div>
      {error.value !== null && (
        <p class={styles.error} role="alert">
          Buzzer: {error.value}
        </p>
      )}
      <p class={styles.footnote}>High is the loudest: the buzzer resonates around 2 kHz.</p>
    </Card>
  )
}
