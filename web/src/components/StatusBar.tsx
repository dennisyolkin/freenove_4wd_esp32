import { linkRttMs, linkState, type LinkState } from '../state/link'
import { status } from '../state/status'
import { signalQuality, type SignalQuality } from '../utils/format'
import { BatteryIcon, PlugIcon, WifiIcon } from './icons'
import { StopButton } from './StopButton'
import styles from './StatusBar.module.css'

/** Always-visible bar at the top: link, Wi-Fi, battery and the emergency stop. */
export function StatusBar() {
  const offline = linkState.value === 'offline'
  return (
    <header class={styles.bar}>
      <span class={styles.title}>Minicar</span>
      {/* Values from the car are dimmed while it doesn't answer: they are the last known ones. */}
      <div class={`${styles.indicators} ${offline ? styles.stale : ''}`}>
        <LinkIndicator />
        <WifiIndicator />
        <BatteryIndicator />
      </div>
      <StopButton />
    </header>
  )
}

const LINK_TEXT: Record<LinkState, string> = {
  connecting: 'Connecting…',
  good: '',
  weak: 'Weak',
  offline: 'Offline',
}

function LinkIndicator() {
  const state = linkState.value
  const rtt = linkRttMs.value
  const showRtt = rtt !== null && (state === 'good' || state === 'weak')
  return (
    <span
      class={`${styles.item} ${styles[state]}`}
      role="status"
      title="Link quality: round-trip time and failures of the last status requests"
    >
      <span class={styles.dot} aria-hidden="true" />
      {LINK_TEXT[state] && <span class={styles.optional}>{LINK_TEXT[state]}</span>}
      {showRtt && <span>{rtt} ms</span>}
    </span>
  )
}

const BARS: Record<SignalQuality, number> = { excellent: 4, good: 3, fair: 2, poor: 1 }

function WifiIndicator() {
  const wifi = status.value?.wifi
  if (!wifi) return null
  const label = wifi.connected
    ? `Wi-Fi ${wifi.rssi} dBm (${signalQuality(wifi.rssi)})`
    : 'Wi-Fi disconnected'
  return (
    <span
      class={styles.item}
      title={`${label}. How well the car hears the router; the link dot shows both directions.`}
      aria-label={label}
    >
      <WifiIcon bars={wifi.connected ? BARS[signalQuality(wifi.rssi)] : 0} />
    </span>
  )
}

/** Battery levels that change the color. */
const BATTERY_WARN_PERCENT = 20
const BATTERY_LOW_PERCENT = 10

function BatteryIndicator() {
  const current = status.value
  if (!current) return null
  const battery = current.battery

  if (battery === null) {
    return <span class={styles.item}>Battery ?</span>
  }
  if (!battery.present) {
    return (
      <span class={styles.item} title="No battery voltage: running on USB power">
        <PlugIcon />
        <span>USB</span>
      </span>
    )
  }

  const level =
    battery.percent <= BATTERY_LOW_PERCENT
      ? styles.low
      : battery.percent <= BATTERY_WARN_PERCENT
        ? styles.warn
        : ''
  const volts = (battery.voltage_mv / 1000).toFixed(1)
  return (
    <span
      class={`${styles.item} ${level}`}
      title="Estimated from the voltage, which drops while the motors draw current"
    >
      <BatteryIcon level={battery.percent / 100} />
      <span class={styles.optional}>{volts} V ·</span>
      <span>{battery.percent}%</span>
    </span>
  )
}
