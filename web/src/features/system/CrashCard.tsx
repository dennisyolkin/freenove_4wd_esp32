import { useSignal } from '@preact/signals'
import { api } from '../../api/client'
import type { Crash } from '../../api/types'
import { Card } from '../../components/Card'
import { Detail, DetailList } from '../../components/DetailList'
import { ResourceView } from '../../components/ResourceView'
import { useResource } from '../../state/resource'
import { crashInfo, systemInfo } from '../../state/system'
import styles from './system.module.css'

/** What the car saved about its last crash. Reloads after a restart, so a new crash shows up. */
export function CrashCard() {
  useResource(crashInfo)
  return (
    <Card title="Last crash">
      <ResourceView resource={crashInfo}>
        {({ crash }) =>
          crash ? <CrashDetails crash={crash} /> : <p class={styles.muted}>No crash saved.</p>
        }
      </ResourceView>
    </Card>
  )
}

function CrashDetails({ crash }: { crash: Crash }) {
  const runningBuild = systemInfo.data.value?.firmware.build_id
  return (
    <>
      <DetailList>
        <Detail label="Reason">
          <span class={styles.problem}>{crash.reason}</span>
        </Detail>
        <Detail label="Task" mono>
          {crash.task}
        </Detail>
        <Detail label="Build ID">
          <span class={styles.mono}>{crash.build_id}</span>
          {runningBuild &&
            (runningBuild === crash.build_id ? ' (running now)' : ' (another build)')}
        </Detail>
        <Detail label="Code addresses" mono>
          {crash.backtrace.join(' ')}
          {!crash.backtrace_ok && ' (damaged)'}
        </Detail>
      </DetailList>
      <p class={styles.muted}>
        For function names and lines, connect USB and run <code>idf.py coredump-info</code> before
        building again.
      </p>
      <ClearButton />
    </>
  )
}

function ClearButton() {
  const clearing = useSignal(false)
  const error = useSignal<string | null>(null)

  async function clear() {
    clearing.value = true
    try {
      await api.clearCrash()
      error.value = null
      await crashInfo.reload()
    } catch (cause) {
      error.value = cause instanceof Error ? cause.message : String(cause)
    } finally {
      clearing.value = false
    }
  }

  return (
    <>
      <button type="button" disabled={clearing.value} onClick={() => void clear()}>
        {clearing.value ? 'Clearing…' : 'Clear'}
      </button>
      {error.value !== null && (
        <p class={styles.problem} role="alert">
          {error.value}
        </p>
      )}
    </>
  )
}
