import { Card } from '../../components/Card'
import { Detail, DetailList } from '../../components/DetailList'
import { ResourceView } from '../../components/ResourceView'
import { status } from '../../state/status'
import { systemInfo } from '../../state/system'
import { formatBytes } from '../../utils/format'

/** The ESP32 module: chip and memory chips. */
export function HardwareCard() {
  return (
    <Card title="Hardware">
      <ResourceView resource={systemInfo}>
        {({ chip, flash_bytes, psram_bytes }) => (
          <DetailList>
            <Detail label="Chip">
              {chip.model.toUpperCase()} {chip.revision}
            </Detail>
            <Detail label="CPU">
              {chip.cores} cores, {chip.cpu_mhz} MHz
            </Detail>
            <Detail label="Flash">{flash_bytes ? formatBytes(flash_bytes) : 'Unknown'}</Detail>
            <Detail label="PSRAM">
              <Psram bytes={psram_bytes} />
            </Detail>
            <Detail label="MAC" mono>
              {chip.mac ?? 'Unknown'}
            </Detail>
          </DetailList>
        )}
      </ResourceView>
    </Card>
  )
}

/** The ESP32 can only map 4 MB of PSRAM at a time, so a bigger chip is partly unused. */
function Psram({ bytes }: { bytes: number }) {
  if (!bytes) return <>None</>
  const usable = status.value?.heap.psram?.total
  return (
    <>
      {formatBytes(bytes)}
      {usable !== undefined && usable < bytes && ` (${formatBytes(usable)} usable)`}
    </>
  )
}
