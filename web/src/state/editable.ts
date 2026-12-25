import { batch, computed, signal, type ReadonlySignal } from '@preact/signals'
import { createCommandSender } from './commandSender'
import { createResource, type Resource } from './resource'

/*
 * A resource that can also be changed from the page, e.g. the LED colors.
 *
 * A change shows up at once and is then sent; if that fails, the last state the car is known to
 * have comes back. Every command carries the complete state, so when changes come faster than
 * the car answers, skipping the ones in between loses nothing.
 */

export interface Editable<T> extends Resource<T> {
  /** Why the last change failed, or null. */
  changeError: ReadonlySignal<string | null>
  change(next: T): Promise<void>
}

export function createEditable<T>(
  load: () => Promise<T>,
  send: (state: T) => Promise<unknown>,
): Editable<T> {
  /** Last state the car reported or accepted. */
  const confirmed = signal<T | null>(null)
  /** The newest change made here, shown ahead of the confirmed state. */
  const edited = signal<T | null>(null)
  const changeError = signal<string | null>(null)
  let changeCount = 0

  const sender = createCommandSender(async (state: T) => {
    await send(state)
    confirmed.value = state
  })

  const resource = createResource(async () => {
    const countBefore = changeCount
    const wasSending = sender.busy()
    const state = await load()
    // If a change was on its way meanwhile, this answer may be from before it: ignore it then.
    if (!wasSending && changeCount === countBefore) {
      batch(() => {
        confirmed.value = state
        edited.value = null
      })
    }
    return state
  })

  return {
    ...resource,
    data: computed(() => edited.value ?? confirmed.value),
    changeError,
    async change(next) {
      changeCount++
      edited.value = next
      changeError.value = null
      try {
        await sender.submit(next)
        // The car answers again: clear an old load error by loading now.
        if (resource.error.value !== null && !sender.busy()) void resource.reload()
      } catch (cause) {
        // A newer change is already on its way. It carries the complete state, so this failure
        // no longer matters.
        if (sender.busy()) return
        batch(() => {
          changeError.value = cause instanceof Error ? cause.message : String(cause)
          edited.value = null
        })
        // After a timeout the car may have applied the change after all: ask it.
        void resource.reload()
      }
    },
  }
}
