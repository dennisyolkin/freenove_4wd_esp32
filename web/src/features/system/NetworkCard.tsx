import { Card } from '../../components/Card'
import { Detail, DetailList } from '../../components/DetailList'
import { linkRttMs, linkState, type LinkState } from '../../state/link'
import { status } from '../../state/status'
import { signalQuality } from '../../utils/format'
import styles from './system.module.css'

const LINK_TEXT: Record<LinkState, string> = {
  connecting: 'Connecting…',
  good: 'Good',
  weak: 'Weak',
  offline: 'Offline',
}

export function NetworkCard() {
  const wifi = status.value?.wifi
  const rtt = linkRttMs.value
  return (
    <Card title="Network">
      <DetailList>
        <Detail label="Link">
          {LINK_TEXT[linkState.value]}
          {rtt !== null && linkState.value !== 'offline' && `, ${rtt} ms round trip`}
        </Detail>
        {/* Inside this branch TypeScript knows wifi.connected === true, so ssid/rssi/ip exist. */}
        {wifi?.connected && (
          <>
            <Detail label="Wi-Fi">{wifi.ssid}</Detail>
            <Detail label="Signal">
              {wifi.rssi} dBm <span class={styles.muted}>({signalQuality(wifi.rssi)})</span>
            </Detail>
            <Detail label="IP address" mono>
              {wifi.ip}
            </Detail>
          </>
        )}
      </DetailList>
    </Card>
  )
}
