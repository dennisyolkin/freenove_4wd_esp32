import { Card } from '../../components/Card'
import { ResourceView } from '../../components/ResourceView'
import { Slider } from '../../components/Slider'
import { MATRIX_BRIGHTNESS_MAX, matrixState } from '../../state/matrix'
import { useResource } from '../../state/resource'
import styles from './diagnostics.module.css'

/** Pictures of 8 rows with 16 LEDs each: '#' = on, '.' = off. */
const PATTERNS: { name: string; rows: string[] }[] = [
  { name: 'All on', rows: Array<string>(8).fill('#'.repeat(16)) },
  {
    name: 'Checker',
    rows: Array.from({ length: 8 }, (_, y) => (y % 2 ? '.#' : '#.').repeat(8)),
  },
  {
    name: 'Eyes',
    rows: [
      '................',
      '..##........##..',
      '.#..#......#..#.',
      '.#..#......#..#.',
      '..##........##..',
      '................',
      '....########....',
      '................',
    ],
  },
  { name: 'Clear', rows: Array<string>(8).fill('.'.repeat(16)) },
]

/** Test pictures for the LED matrix, if it is plugged in. */
export function MatrixCard() {
  useResource(matrixState)
  const error = matrixState.changeError.value
  return (
    <Card title="LED matrix">
      <ResourceView resource={matrixState}>
        {(state) =>
          state.connected ? (
            <>
              <div class={styles.buttons}>
                {PATTERNS.map(({ name, rows }) => (
                  <button
                    key={name}
                    type="button"
                    onClick={() => void matrixState.change({ ...state, rows })}
                  >
                    {name}
                  </button>
                ))}
              </div>
              <Slider
                label="Brightness"
                unit={` of ${MATRIX_BRIGHTNESS_MAX}`}
                min={0}
                max={MATRIX_BRIGHTNESS_MAX}
                value={state.brightness}
                onInput={(brightness) => void matrixState.change({ ...state, brightness })}
              />
              <p class={styles.note}>0 is the dimmest level, not off.</p>
            </>
          ) : (
            <>
              <p class={styles.value}>Not connected</p>
              <p class={styles.note}>
                Normal while the head carries the ultrasonic sensor. The car looks for the matrix
                only when it starts, so restart it after plugging one in.
              </p>
            </>
          )
        }
      </ResourceView>
      {error !== null && (
        <p class={styles.error} role="alert">
          LED matrix: {error}
        </p>
      )}
    </Card>
  )
}
