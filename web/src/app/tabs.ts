import type { ComponentType } from 'preact'
import { ChipIcon, PulseIcon, SteeringIcon } from '../components/icons'
import { DiagnosticsTab } from '../features/diagnostics/DiagnosticsTab'
import { DriveTab } from '../features/drive/DriveTab'
import { SystemTab } from '../features/system/SystemTab'

/*
 * The one list of tabs. Adding a tab = one folder under features/ and one entry here;
 * the tab bar, the router and the page title all read this list.
 */

export type TabId = 'drive' | 'diagnostics' | 'system'

export interface Tab {
  id: TabId
  label: string
  Icon: ComponentType<{ class?: string }>
  Component: ComponentType
}

export const TABS: readonly Tab[] = [
  { id: 'drive', label: 'Drive', Icon: SteeringIcon, Component: DriveTab },
  { id: 'diagnostics', label: 'Diagnostics', Icon: PulseIcon, Component: DiagnosticsTab },
  { id: 'system', label: 'System', Icon: ChipIcon, Component: SystemTab },
]

export const DEFAULT_TAB: TabId = 'diagnostics'

/** Type guard: inside `if (isTabId(x))`, TypeScript treats x as a TabId. */
export function isTabId(value: string): value is TabId {
  return TABS.some((tab) => tab.id === value)
}
