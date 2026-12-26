import { batch, computed, signal } from '@preact/signals'
import { api } from '../api/client'
import type { BatteryState, Status } from '../api/types'
import { recordPoll } from './link'
import { createPoller } from './polling'

/*
 * Shared state lives in signals. Components that read `.value` re-render automatically
 * when it changes; they never fetch data themselves. Swapping polling for a WebSocket
 * later only changes this file.
 */

/** Latest status from the car, or null before the first successful response. */
export const status = signal<Status | null>(null)
/** 'ok' also if the battery is off or can't be read. */
export const batteryState = computed<BatteryState>(() => {
  const battery = status.value?.battery
  return battery?.present ? battery.state : 'ok'
})
/** Counts restarts seen while the page is open: the car's uptime went backwards. */
export const restarts = signal(0)
export const lastUpdated = signal<Date | null>(null)

const POLL_INTERVAL_MS = 2000

async function poll(): Promise<void> {
  const started = performance.now()
  try {
    const next = await api.getStatus()
    // batch(): apply several signal updates as one change, so components re-render once.
    batch(() => {
      if (status.value && next.uptime_s < status.value.uptime_s) restarts.value++
      status.value = next
      lastUpdated.value = new Date()
      recordPoll(performance.now() - started)
    })
  } catch {
    recordPoll(null) // keep the last known status; the UI shows it as stale
  }
}

const poller = createPoller(poll, POLL_INTERVAL_MS)

export const startStatusPolling = poller.start
export const stopStatusPolling = poller.stop
