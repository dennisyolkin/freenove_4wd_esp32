import { useSignal } from '@preact/signals'
import type { Leds, Rgb } from '../../api/types'
import { Card } from '../../components/Card'
import { ResourceView } from '../../components/ResourceView'
import { Slider } from '../../components/Slider'
import { LED_BRIGHTNESS_MAX, ledsState } from '../../state/leds'
import { useResource } from '../../state/resource'
import styles from './diagnostics.module.css'

interface Swatch {
  name: string
  rgb: Rgb
}

const OFF: Rgb = [0, 0, 0]

/** Red, green and blue each test one of the three light sources inside an LED. */
const SWATCHES: Swatch[] = [
  { name: 'Red', rgb: [255, 0, 0] },
  { name: 'Green', rgb: [0, 255, 0] },
  { name: 'Blue', rgb: [0, 0, 255] },
  { name: 'White', rgb: [255, 255, 255] },
  { name: 'Yellow', rgb: [255, 255, 0] },
  { name: 'Cyan', rgb: [0, 255, 255] },
  { name: 'Magenta', rgb: [255, 0, 255] },
  { name: 'Off', rgb: OFF },
]

/** Position in the chain (0 = first LED) of each LED, seen from behind the car. */
const FRONT = { left: [0, 1, 2], right: [3, 4, 5] }
const REAR = { left: [11, 10, 9], right: [8, 7, 6] }

/** The 12 RGB LEDs: pick a color, then tap the LEDs that should get it. */
export function LedsCard() {
  useResource(ledsState)
  const selected = useSignal(SWATCHES[0])
  const error = ledsState.changeError.value

  const setAll = (state: Leds, rgb: Rgb) =>
    void ledsState.change({ ...state, leds: state.leds.map(() => rgb) })
  const setOne = (state: Leds, index: number) =>
    void ledsState.change({
      ...state,
      leds: state.leds.map((rgb, i) => (i === index ? selected.value.rgb : rgb)),
    })

  return (
    <Card title="RGB LEDs">
      <ResourceView resource={ledsState}>
        {(state) => (
          <>
            <div class={styles.swatches} role="group" aria-label="Color">
              {SWATCHES.map((swatch) => (
                <button
                  key={swatch.name}
                  type="button"
                  class={styles.swatch}
                  style={colorStyle(swatch.rgb)}
                  aria-pressed={swatch === selected.value}
                  onClick={() => (selected.value = swatch)}
                >
                  {swatch.name}
                </button>
              ))}
            </div>
            <LedRow label="Front" row={FRONT} state={state} onTap={(i) => setOne(state, i)} />
            <LedRow label="Rear" row={REAR} state={state} onTap={(i) => setOne(state, i)} />
            <div class={styles.buttons}>
              <button type="button" onClick={() => setAll(state, selected.value.rgb)}>
                Set all
              </button>
              <button type="button" onClick={() => setAll(state, OFF)}>
                All off
              </button>
            </div>
            <Slider
              label="Brightness"
              unit={` of ${LED_BRIGHTNESS_MAX}`}
              min={0}
              max={LED_BRIGHTNESS_MAX}
              value={state.brightness}
              onInput={(brightness) => void ledsState.change({ ...state, brightness })}
            />
          </>
        )}
      </ResourceView>
      {error !== null && (
        <p class={styles.error} role="alert">
          LEDs: {error}
        </p>
      )}
      <p class={styles.note}>Pick a color, then tap an LED. Seen from behind the car.</p>
    </Card>
  )
}

interface LedRowProps {
  label: string
  row: { left: number[]; right: number[] }
  state: Leds
  onTap(index: number): void
}

function LedRow({ label, row, state, onTap }: LedRowProps) {
  const led = (index: number) => (
    <button
      key={index}
      type="button"
      class={styles.led}
      style={colorStyle(state.leds[index])}
      aria-label={`LED ${index + 1}`}
      onClick={() => onTap(index)}
    >
      {index + 1}
    </button>
  )
  return (
    <>
      <p class={styles.note}>{label}</p>
      <div class={styles.ledRow}>
        <div class={styles.ledGroup}>{row.left.map(led)}</div>
        <div class={styles.ledGroup}>{row.right.map(led)}</div>
      </div>
    </>
  )
}

/** Button filled with an LED's color. Off is grey: a plain button would look like a white LED. */
function colorStyle([r, g, b]: Rgb): { background: string; color: string } {
  if (r + g + b === 0) return { background: 'var(--color-border)', color: 'var(--color-text)' }
  // How bright the eye sees the color: green counts most, blue least.
  const luminance = 0.299 * r + 0.587 * g + 0.114 * b
  return { background: `rgb(${r} ${g} ${b})`, color: luminance > 140 ? '#000' : '#fff' }
}
