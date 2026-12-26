import { useEffect } from 'preact/hooks'
import type { Wheel } from '../../api/types'
import { Card } from '../../components/Card'
import { HoldButton } from '../../components/HoldButton'
import { Slider } from '../../components/Slider'
import {
  holdMotors,
  MOTOR_SPEED,
  motorError,
  motorHold,
  motorSpeed,
  releaseMotors,
  type Direction,
  type MotorTarget,
} from '../../state/motors'
import { batteryState, status } from '../../state/status'
import styles from './diagnostics.module.css'

interface Side {
  title: string
  front: Wheel
  rear: Wheel
}

const LEFT: Side = { title: 'Left', front: 'm1', rear: 'm2' }
const RIGHT: Side = { title: 'Right', front: 'm3', rear: 'm4' }

/** Runs one wheel, or all of them, while a button is held. */
export function MotorsCard() {
  useEffect(() => releaseMotors, []) // leaving the tab releases the button
  const battery = status.value?.battery
  return (
    <Card title="Motors">
      <Slider
        label="Speed"
        unit="%"
        min={MOTOR_SPEED.min}
        max={MOTOR_SPEED.max}
        step={MOTOR_SPEED.step}
        value={motorSpeed.value}
        onInput={(speed) => (motorSpeed.value = speed)}
      />
      <div class={styles.wheels}>
        <WheelColumn side={LEFT} />
        <WheelColumn side={RIGHT} />
      </div>
      <MotorRow target="all" name="All" description="All wheels" />
      {motorError.value !== null && (
        <p class={styles.error} role="alert">
          Motors: {motorError.value}
        </p>
      )}
      <p class={styles.note}>
        {battery?.present === false
          ? 'The motors need the battery: switch it on.'
          : batteryState.value === 'empty'
            ? 'Blocked until the battery is charged.'
            : 'Runs while you hold a button. Lift the car first.'}
      </p>
    </Card>
  )
}

function WheelColumn({ side: { title, front, rear } }: { side: Side }) {
  return (
    <div>
      <p class={styles.note}>{title}</p>
      <MotorRow target={front} name="Front" description={`Front ${title.toLowerCase()}`} />
      <MotorRow target={rear} name="Rear" description={`Rear ${title.toLowerCase()}`} />
    </div>
  )
}

interface MotorRowProps {
  target: MotorTarget
  name: string
  /** Full name for screen readers: the row alone doesn't say which side it is on. */
  description: string
}

function MotorRow({ target, name, description }: MotorRowProps) {
  return (
    <div class={styles.motorRow}>
      <span>
        {name}
        {target !== 'all' && <span class={styles.motorId}>{target.toUpperCase()}</span>}
      </span>
      <MotorButton target={target} direction={1} label={`${description} forward`} />
      <MotorButton target={target} direction={-1} label={`${description} backward`} />
    </div>
  )
}

interface MotorButtonProps {
  target: MotorTarget
  direction: Direction
  label: string
}

function MotorButton({ target, direction, label }: MotorButtonProps) {
  // Only this button's own hold: a late "up" event must not end another button's.
  const isHeld = () => {
    const hold = motorHold.value
    return hold?.target === target && hold.direction === direction
  }
  return (
    <HoldButton
      label={label}
      active={isHeld()}
      onPress={() => holdMotors({ target, direction })}
      onRelease={() => {
        if (isHeld()) releaseMotors()
      }}
    >
      {direction === 1 ? '▲' : '▼'}
    </HoldButton>
  )
}
