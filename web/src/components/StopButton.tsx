import { emergencyStop, estopState, type EstopState } from '../state/estop'
import { StopIcon } from './icons'
import styles from './StopButton.module.css'

const LABELS: Record<EstopState, string> = {
  idle: 'Stop',
  sending: 'Stopping…',
  stopped: 'Stopped',
  failed: 'No answer',
}

/** Emergency stop: one tap, no confirmation. Also bound to Esc (see App). */
export function StopButton() {
  const state = estopState.value
  return (
    <button
      type="button"
      class={`${styles.button} ${styles[state]}`}
      onClick={() => void emergencyStop()}
      title="Stop motors and buzzer (Esc)"
    >
      <StopIcon />
      <span aria-live="polite">{LABELS[state]}</span>
    </button>
  )
}
