import { CardGrid } from '../../components/Card'
import { useResource } from '../../state/resource'
import { systemInfo } from '../../state/system'
import { CrashCard } from './CrashCard'
import { FirmwareCard } from './FirmwareCard'
import { FirmwareUpdateCard } from './FirmwareUpdateCard'
import { HardwareCard } from './HardwareCard'
import { I2cCard } from './I2cCard'
import { MemoryCard } from './MemoryCard'
import { NetworkCard } from './NetworkCard'

/** Firmware and hardware details of the car, and firmware updates. */
export function SystemTab() {
  useResource(systemInfo) // here, not in a card: two cards show it
  return (
    <CardGrid>
      <FirmwareCard />
      <FirmwareUpdateCard />
      <MemoryCard />
      <NetworkCard />
      <HardwareCard />
      <I2cCard />
      <CrashCard />
    </CardGrid>
  )
}
