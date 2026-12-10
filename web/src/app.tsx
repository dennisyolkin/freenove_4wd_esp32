import { useEffect } from 'preact/hooks'
import { ConnectionBadge } from './components/ConnectionBadge'
import { StatusPanel } from './components/StatusPanel'
import { startStatusPolling, stopStatusPolling } from './state/status'
import styles from './app.module.css'

export function App() {
  // Runs once after the first render; the returned function runs on unmount.
  useEffect(() => {
    startStatusPolling()
    return stopStatusPolling
  }, [])

  return (
    <div class={styles.layout}>
      <header class={styles.header}>
        <h1 class={styles.title}>Minicar</h1>
        <ConnectionBadge />
      </header>
      <main class={styles.panels}>
        <StatusPanel />
      </main>
    </div>
  )
}
