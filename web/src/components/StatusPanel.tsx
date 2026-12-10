import type { Status } from '../api/types'
import { connection, lastUpdated, status } from '../state/status'
import { formatBytes, formatDuration, signalQuality } from '../utils/format'
import styles from './StatusPanel.module.css'

/** System health of the car: uptime, memory, Wi-Fi, firmware. */
export function StatusPanel() {
  const current = status.value
  const stale = connection.value === 'offline'

  return (
    <section class={`${styles.panel} ${stale ? styles.stale : ''}`}>
      <h2 class={styles.title}>Status</h2>
      {current ? (
        <StatusDetails status={current} />
      ) : (
        <p class={styles.muted}>Waiting for the car…</p>
      )}
      {lastUpdated.value && (
        <p class={styles.muted}>Updated {lastUpdated.value.toLocaleTimeString()}</p>
      )}
    </section>
  )
}

function StatusDetails({ status }: { status: Status }) {
  const { wifi, heap, firmware } = status
  return (
    <dl class={styles.list}>
      <dt>Uptime</dt>
      <dd>{formatDuration(status.uptime_s)}</dd>

      <dt>Free heap</dt>
      <dd>
        {formatBytes(heap.free)}{' '}
        <span class={styles.muted}>(min {formatBytes(heap.min_free)})</span>
      </dd>

      <dt>Wi-Fi</dt>
      {/* Inside this branch TypeScript knows wifi.connected === true, so ssid/rssi/ip exist. */}
      {wifi.connected ? (
        <dd>
          {wifi.ssid}, {wifi.rssi} dBm{' '}
          <span class={styles.muted}>({signalQuality(wifi.rssi)})</span>
          <br />
          <span class={styles.mono}>{wifi.ip}</span>
        </dd>
      ) : (
        <dd>disconnected</dd>
      )}

      <dt>Firmware</dt>
      <dd>
        <span class={styles.mono}>{firmware.version}</span>{' '}
        <span class={styles.muted}>
          (IDF {firmware.idf}, {firmware.partition})
        </span>
      </dd>

      <dt>Last reset</dt>
      <dd>{status.reset_reason}</dd>
    </dl>
  )
}
