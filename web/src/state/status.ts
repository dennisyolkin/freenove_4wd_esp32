import { batch, signal } from '@preact/signals'
import { api } from '../api/client'
import type { Status } from '../api/types'

/*
 * Shared state lives in signals. Components that read `.value` re-render automatically
 * when it changes; they never fetch data themselves. Swapping polling for a WebSocket
 * later only changes this file.
 */

export type Connection = 'connecting' | 'online' | 'offline'

/** Latest status from the car, or null before the first successful response. */
export const status = signal<Status | null>(null)
export const connection = signal<Connection>('connecting')
export const lastUpdated = signal<Date | null>(null)

const POLL_INTERVAL_MS = 2000

let running = false
let timer: ReturnType<typeof setTimeout> | undefined

async function poll(): Promise<void> {
  try {
    const next = await api.getStatus()
    // batch(): apply several signal updates as one change, so components re-render once.
    batch(() => {
      status.value = next
      lastUpdated.value = new Date()
      connection.value = 'online'
    })
  } catch {
    connection.value = 'offline' // keep the last known status, shown as stale
  } finally {
    // Schedule the next poll only after this one finished: a slow car never gets overlapping requests.
    if (running) {
      timer = setTimeout(poll, POLL_INTERVAL_MS)
    }
  }
}

export function startStatusPolling(): void {
  if (running) return
  running = true
  void poll() // `void` marks a promise we deliberately don't await
}

export function stopStatusPolling(): void {
  running = false
  clearTimeout(timer)
}
