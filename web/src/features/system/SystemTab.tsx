import { CardGrid } from '../../components/Card'
import { StatusPanel } from './StatusPanel'

/** Firmware and hardware details of the car (OTA updates will live here too). */
export function SystemTab() {
  return (
    <CardGrid>
      <StatusPanel />
    </CardGrid>
  )
}
