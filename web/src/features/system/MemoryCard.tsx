import type { HeapRegion } from '../../api/types'
import { Card } from '../../components/Card'
import { Meter } from '../../components/Meter'
import { status } from '../../state/status'
import { formatBytes } from '../../utils/format'
import styles from './system.module.css'

/** Heap use. Internal RAM is the scarce part: Wi-Fi, DMA buffers and task stacks need it. */
export function MemoryCard() {
  const heap = status.value?.heap
  return (
    <Card title="Memory">
      {heap ? (
        <>
          <Region label="Internal RAM" region={heap.internal} />
          {heap.psram && <Region label="PSRAM" region={heap.psram} />}
        </>
      ) : (
        <p class={styles.muted}>Waiting for the car…</p>
      )}
    </Card>
  )
}

function Region({ label, region }: { label: string; region: HeapRegion }) {
  const { total, free, min_free, largest_block } = region
  return (
    <Meter
      label={label}
      used={total - free}
      total={total}
      peak={total - min_free}
      value={`${formatBytes(free)} free of ${formatBytes(total)}`}
    >
      Lowest since boot {formatBytes(min_free)}, largest block {formatBytes(largest_block)}
    </Meter>
  )
}
