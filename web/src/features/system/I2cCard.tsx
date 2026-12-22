import type { I2cDevice } from '../../api/types'
import { Card } from '../../components/Card'
import { ResourceView } from '../../components/ResourceView'
import { useResource } from '../../state/resource'
import { i2cScan } from '../../state/system'
import styles from './system.module.css'

/** 113 -> "0x71" */
const hex = (address: number) => `0x${address.toString(16).toUpperCase().padStart(2, '0')}`

/** Which chips answer on the I2C bus. Scans on request only: motors and servos share the bus. */
export function I2cCard() {
  useResource(i2cScan)
  return (
    <Card title="I²C devices">
      <ResourceView resource={i2cScan}>
        {({ devices, unexpected }) => (
          <ul class={styles.devices}>
            {devices.map((device) => (
              <Device key={device.address} device={device} />
            ))}
            {unexpected.map((address) => (
              <li key={address}>
                <span class={styles.mono}>{hex(address)}</span>
                <span>Unknown device</span>
                <span class={styles.muted}>Unexpected</span>
              </li>
            ))}
          </ul>
        )}
      </ResourceView>
      <button type="button" disabled={i2cScan.loading.value} onClick={() => void i2cScan.reload()}>
        {i2cScan.loading.value ? 'Scanning…' : 'Scan again'}
      </button>
    </Card>
  )
}

function Device({ device }: { device: I2cDevice }) {
  const { address, chip, role, found, optional } = device
  return (
    <li>
      <span class={styles.mono}>{hex(address)}</span>
      <span>
        {chip}
        <span class={styles.role}>{optional ? `${role}, optional` : role}</span>
      </span>
      {found ? (
        <span class={styles.ok}>Found</span>
      ) : optional ? (
        <span class={styles.muted}>Not connected</span>
      ) : (
        <span class={styles.problem}>Missing</span>
      )}
    </li>
  )
}
