import { signal, type ReadonlySignal } from '@preact/signals'
import { api } from '../api/client'
import type { HeadAngles } from '../api/types'
import { createHeldControl } from './heldControl'
import { CENTER_DEG } from './servos'

/*
 * Turning the head while driving. The control sets how fast the head turns, not where it points,
 * so it stays where the driver leaves it. The page works out the angles; drive.ts sends them.
 */

/** How fast the head turns: both -1..1, to the right and up. */
export interface HeadMotion {
  pan: number
  tilt: number
}

interface Limits {
  min: number
  max: number
}

/** At full deflection. */
const DEG_PER_SECOND = 60
/** After a slow answer the head continues from where it is, instead of catching up with a jump. */
const MAX_STEP_MS = 150

const angles = signal<HeadAngles | null>(null)
/** Where the head points: the last commanded angles, in whole degrees. Null while unknown. */
export const headAngles: ReadonlySignal<HeadAngles | null> = angles

const motion = createHeldControl<HeadMotion>()
let limits: Record<keyof HeadAngles, Limits> | null = null
/** The angles while moving, with fractions: slow movements are less than a degree per step. */
let exact: HeadAngles | null = null
let lastStep = 0
/** `angles` was changed here and not sent yet. */
let unsent = false

/** Load the servos' limits, unless they are known already. */
export async function loadHeadLimits(): Promise<void> {
  if (limits) return
  const { servos } = await api.getServos()
  const pan = servos.find((s) => s.name === 'pan')
  const tilt = servos.find((s) => s.name === 'tilt')
  if (pan && tilt) limits = { pan, tilt }
}

function point(next: HeadAngles): void {
  const { pan, tilt } = { pan: Math.round(next.pan), tilt: Math.round(next.tilt) }
  if (pan === angles.value?.pan && tilt === angles.value.tilt) return
  angles.value = { pan, tilt }
  unsent = true
}

/** Turn the head like this until the next call, or until letGoOfHead(). */
export function moveHead(next: HeadMotion, allowed: boolean): void {
  const starting = !motion.value
  motion.hold(next, allowed && limits !== null && angles.value !== null)
  if (starting && motion.value) {
    exact = angles.value
    lastStep = performance.now()
  }
}

export const letGoOfHead = motion.letGo
export const interruptHead = motion.interrupt

/** Point the head straight ahead. */
export function lookAhead(): void {
  if (!angles.value) return // not connected
  motion.interrupt()
  point({ pan: CENTER_DEG, tilt: CENTER_DEG })
}

/** Advance the movement up to now. Returns the angles to send, or null if they didn't change. */
export function nextHeadAngles(): HeadAngles | null {
  if (motion.value && limits && exact) {
    const now = performance.now()
    const degrees = (DEG_PER_SECOND * Math.min(now - lastStep, MAX_STEP_MS)) / 1000
    lastStep = now
    const clamp = (value: number, { min, max }: Limits) => Math.min(max, Math.max(min, value))
    exact = {
      pan: clamp(exact.pan + motion.value.pan * degrees, limits.pan),
      tilt: clamp(exact.tilt + motion.value.tilt * degrees, limits.tilt),
    }
    point(exact)
  }
  if (!unsent) return null
  unsent = false
  return angles.value
}

/** The car reports its angles, e.g. after a restart or when something else moved the head. */
export function reportHeadAngles({ pan, tilt }: HeadAngles): void {
  if (motion.value || unsent) return // ours are newer
  if (pan !== angles.value?.pan || tilt !== angles.value.tilt) angles.value = { pan, tilt }
}

/** The connection ended: the angles are unknown until the car reports them again. */
export function forgetHeadAngles(): void {
  motion.interrupt()
  angles.value = null
  unsent = false
}
