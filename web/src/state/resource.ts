import { computed, signal, untracked, useSignalEffect, type ReadonlySignal } from '@preact/signals'
import { linkState } from './link'
import { restarts } from './status'

/*
 * Data that is loaded once instead of polled: facts that don't change while the car runs
 * (/api/system) or that are only worth fetching on request (/api/i2c).
 */

export interface Resource<T> {
  /** Last successful result, kept while reloading and after an error; null before the first one. */
  data: ReadonlySignal<T | null>
  error: ReadonlySignal<string | null>
  loading: ReadonlySignal<boolean>
  reload(): Promise<void>
}

export function createResource<T>(load: () => Promise<T>): Resource<T> {
  const data = signal<T | null>(null)
  const error = signal<string | null>(null)
  const loading = signal(false)

  async function reload(): Promise<void> {
    if (loading.value) return
    loading.value = true
    try {
      data.value = await load()
      error.value = null
    } catch (cause) {
      error.value = cause instanceof Error ? cause.message : String(cause)
    } finally {
      loading.value = false
    }
  }

  return { data, error, loading, reload }
}

const reachable = computed(() => linkState.value !== 'offline')

/**
 * Loads the resource when the component appears, and again when the car comes back after an
 * outage or has restarted (it may run a different firmware then).
 */
export function useResource(resource: Resource<unknown>): void {
  // Re-runs whenever a signal read inside it changes, like a component re-renders.
  useSignalEffect(() => {
    void restarts.value // read only to subscribe
    if (reachable.value) {
      // untracked(): reload() reads signals too, but those must not re-trigger this effect.
      untracked(() => void resource.reload())
    }
  })
}
