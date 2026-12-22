/*
 * Plain words for `reset_reason` in /api/status (see reset_reason_str() in api_status.c).
 * `problem` marks restarts nobody asked for.
 */

interface ResetInfo {
  text: string
  problem: boolean
}

const REASONS: Record<string, ResetInfo> = {
  power_on: { text: 'Power on', problem: false },
  external_pin: { text: 'Reset button', problem: false },
  software: { text: 'Restart by the firmware', problem: false },
  deep_sleep: { text: 'Wake from deep sleep', problem: false },
  panic: { text: 'Crash (panic)', problem: true },
  brownout: { text: 'Voltage dip (brownout)', problem: true },
  interrupt_watchdog: { text: 'Hang (interrupt watchdog)', problem: true },
  task_watchdog: { text: 'Hang (task watchdog)', problem: true },
  other_watchdog: { text: 'Hang (system watchdog)', problem: true },
}

export function describeReset(reason: string): ResetInfo {
  return REASONS[reason] ?? { text: reason, problem: false }
}
