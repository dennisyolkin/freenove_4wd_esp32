import type { AppSlot } from '../../api/types'
import { Card } from '../../components/Card'
import { Detail, DetailList } from '../../components/DetailList'
import { Meter } from '../../components/Meter'
import { ResourceView } from '../../components/ResourceView'
import { status } from '../../state/status'
import { systemInfo } from '../../state/system'
import { formatBytes, formatDuration } from '../../utils/format'
import { describeReset } from './resetReason'
import styles from './system.module.css'

/** What is running, since when, and what the two app slots hold. */
export function FirmwareCard() {
  return (
    <Card title="Firmware">
      <ResourceView resource={systemInfo}>
        {({ firmware, slots }) => (
          <>
            <DetailList>
              <Detail label="Version" mono>
                {firmware.version}
              </Detail>
              <Detail label="Build ID" mono>
                {firmware.build_id}
              </Detail>
              <Detail label="Built">{firmware.built}</Detail>
              <Detail label="ESP-IDF" mono>
                {firmware.idf}
              </Detail>
              <Uptime />
            </DetailList>
            <h3 class={styles.subtitle}>App slots</h3>
            {slots.map((slot) => (
              <Slot key={slot.label} slot={slot} />
            ))}
          </>
        )}
      </ResourceView>
    </Card>
  )
}

/** Its own component, so the status poll re-renders only these rows. */
function Uptime() {
  const current = status.value
  if (!current) return null
  const reset = describeReset(current.reset_reason)
  return (
    <>
      <Detail label="Uptime">{formatDuration(current.uptime_s)}</Detail>
      <Detail label="Last reset">
        <span class={reset.problem ? styles.problem : undefined}>{reset.text}</span>
      </Detail>
    </>
  )
}

function Slot({ slot }: { slot: AppSlot }) {
  const { label, running, image, size_bytes: size } = slot
  return (
    <Meter
      label={running ? `${label} (running)` : label}
      used={image?.size_bytes ?? 0}
      total={size}
      value={image ? `${formatBytes(image.size_bytes)} of ${formatBytes(size)}` : 'Empty'}
    >
      {image && !running && <span class={styles.mono}>{image.version}</span>}
    </Meter>
  )
}
