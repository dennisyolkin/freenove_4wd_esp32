/*
 * Sends commands to the car strictly one after another.
 *
 * The browser uses several connections, so two requests in flight at once can arrive in either
 * order: a "run" could overtake the "stop" sent after it. Waiting for each answer keeps the order.
 *
 * Only the newest waiting command is kept. While a slider is dragged, positions change faster
 * than the car answers, and the ones in between are outdated by the time they could be sent.
 */

export interface CommandSender<C> {
  /** Resolves once the command was sent, or replaced by a newer one; rejects if sending failed. */
  submit(command: C): Promise<void>
  /** True while a command is on its way to the car. */
  busy(): boolean
}

interface Waiting<C> {
  command: C
  resolve(): void
  reject(cause: unknown): void
}

export function createCommandSender<C>(send: (command: C) => Promise<unknown>): CommandSender<C> {
  let inFlight = false
  let waiting: Waiting<C> | null = null

  async function drain(): Promise<void> {
    inFlight = true
    while (waiting) {
      const next: Waiting<C> = waiting
      waiting = null
      try {
        await send(next.command)
        next.resolve()
      } catch (cause) {
        next.reject(cause)
      }
    }
    inFlight = false
  }

  return {
    submit(command) {
      return new Promise<void>((resolve, reject) => {
        waiting?.resolve() // replaced by this newer command
        waiting = { command, resolve, reject }
        if (!inFlight) void drain()
      })
    },
    busy: () => inFlight,
  }
}
