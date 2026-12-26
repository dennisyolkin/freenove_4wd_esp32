import { useEffect } from 'preact/hooks'
import { BatteryBanner } from '../components/BatteryBanner'
import { OfflineBanner } from '../components/OfflineBanner'
import { StatusBar } from '../components/StatusBar'
import { TabBar } from '../components/TabBar'
import { driveState } from '../state/drive'
import { emergencyStop } from '../state/estop'
import { startStatusPolling, stopStatusPolling } from '../state/status'
import { currentTab } from './router'
import { TABS } from './tabs'
import styles from './App.module.css'

/** Esc stops the car from anywhere (desktop). */
function onKeyDown(event: KeyboardEvent): void {
  if (event.key === 'Escape' && !event.repeat) {
    void emergencyStop()
  }
}

export function App() {
  // Runs once after the first render; the returned function runs on unmount.
  useEffect(() => {
    startStatusPolling()
    window.addEventListener('keydown', onKeyDown)
    return () => {
      stopStatusPolling()
      window.removeEventListener('keydown', onKeyDown)
    }
  }, [])

  const tab = TABS.find((t) => t.id === currentTab.value) ?? TABS[0]

  useEffect(() => {
    document.title = `${tab.label} · Minicar`
  }, [tab])

  // While driving, the tab fits the screen instead of scrolling.
  const driving = driveState.value !== 'off'
  return (
    <div class={`${styles.app} ${driving ? styles.driving : ''}`}>
      <StatusBar />
      <TabBar saveSpace={driving} />
      <main class={styles.content}>
        <OfflineBanner />
        {!driving && <BatteryBanner />}{' '}
        {/* the Drive tab has no height to spare, and shows it itself */}
        <tab.Component />
      </main>
    </div>
  )
}
