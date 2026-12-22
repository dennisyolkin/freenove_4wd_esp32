/*
 * Repeats an async task (usually one request to the car) while the page is visible.
 *
 * - No overlap: the next run is scheduled only after the previous one finished, so a slow car
 *   never gets a pile of parallel requests.
 * - Pauses while the browser tab is hidden (another tab, phone screen off): the Wi-Fi link is
 *   weak, and nobody is looking anyway. Becoming visible again runs the task at once.
 */

export interface Poller {
  start(): void
  stop(): void
}

export function createPoller(task: () => Promise<void>, intervalMs: number): Poller {
  let running = false
  let inFlight = false
  let timer: ReturnType<typeof setTimeout> | undefined

  const visible = () => document.visibilityState === 'visible'

  async function run(): Promise<void> {
    clearTimeout(timer)
    inFlight = true
    try {
      await task()
    } finally {
      inFlight = false
      if (running && visible()) {
        timer = setTimeout(run, intervalMs)
      }
    }
  }

  function onVisibilityChange(): void {
    if (!visible()) {
      clearTimeout(timer)
    } else if (running && !inFlight) {
      void run() // `void` marks a promise we deliberately don't await
    }
  }

  return {
    start() {
      if (running) return
      running = true
      document.addEventListener('visibilitychange', onVisibilityChange)
      if (visible()) void run()
    },
    stop() {
      running = false
      clearTimeout(timer)
      document.removeEventListener('visibilitychange', onVisibilityChange)
    },
  }
}
