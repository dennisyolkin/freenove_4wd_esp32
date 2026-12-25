import styles from './Slider.module.css'

interface Props {
  label: string
  value: number
  min: number
  max: number
  step?: number
  /** Shown after the value, e.g. "%". */
  unit: string
  /** Called for every step while dragging. */
  onInput(value: number): void
}

/** Labelled slider with its current value. */
export function Slider({ label, value, min, max, step = 1, unit, onInput }: Props) {
  return (
    <label class={styles.slider}>
      <span class={styles.header}>
        <span>{label}</span>
        <span>
          {value}
          {unit}
        </span>
      </span>
      <input
        type="range"
        min={min}
        max={max}
        step={step}
        value={value}
        aria-valuetext={`${value}${unit}`}
        onInput={(event) => onInput(event.currentTarget.valueAsNumber)}
      />
    </label>
  )
}
