import { computed, signal } from '@preact/signals'

/*
 * Link quality as the browser experiences it: round-trip times and failures of the status polls.
 *
 * Why not just the Wi-Fi RSSI? RSSI is how well the car *hears the router*. The car's transmit
 * power is capped at 8 dBm, so the weak direction is the other one (how well the router hears the
 * car), and only real requests show that.
 *
 * Only /api/status polls are recorded: the same small request every time, so the numbers are
 * comparable (/api/distance, for example, takes ~200 ms by design).
 */

export type LinkState = 'connecting' | 'good' | 'weak' | 'offline'

/** One poll: round-trip time in ms, or null if it failed. */
type Sample = number | null

const HISTORY = 10
/** An idle car answers in ~110 ms (Wi-Fi power save), up to ~380 ms; above this the link is weak. */
const WEAK_RTT_MS = 400

const samples = signal<Sample[]>([])

export function recordPoll(rttMs: number | null): void {
  // A new array (not push) so the signal notices the change.
  samples.value = [...samples.value, rttMs].slice(-HISTORY)
}

function median(values: number[]): number {
  const sorted = [...values].sort((a, b) => a - b)
  const mid = Math.floor(sorted.length / 2)
  return sorted.length % 2 ? sorted[mid] : (sorted[mid - 1] + sorted[mid]) / 2
}

/** Median round-trip time of the recent successful polls, or null if there are none. */
export const linkRttMs = computed(() => {
  const ok = samples.value.filter((s): s is number => s !== null)
  return ok.length ? Math.round(median(ok)) : null
})

/** computed(): derived from other signals and recalculated only when they change. */
export const linkState = computed<LinkState>(() => {
  const s = samples.value
  if (s.length === 0) return 'connecting'
  const last = s.slice(-2)
  if (last.length === 2 && last.every((x) => x === null)) return 'offline'
  if (s.every((x) => x === null)) return 'connecting' // only the very first poll failed so far

  const recentOk = s.slice(-3).every((x) => x !== null)
  const noFailures = s.every((x) => x !== null)
  const rtt = linkRttMs.value
  return recentOk && noFailures && rtt !== null && rtt < WEAK_RTT_MS ? 'good' : 'weak'
})
