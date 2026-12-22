import type { ComponentChildren } from 'preact'
import type { Resource } from '../state/resource'
import styles from './ResourceView.module.css'

interface Props<T> {
  resource: Resource<T>
  /** Renders the loaded data; called only when there is some. */
  children: (data: T) => ComponentChildren
}

/** Shows a resource's data, or that it is loading, or why loading failed (with a retry button). */
export function ResourceView<T>({ resource, children }: Props<T>) {
  const data = resource.data.value
  const error = resource.error.value
  return (
    <>
      {error !== null && (
        <p class={styles.error} role="alert">
          <span>Couldn't load: {error}</span>
          <button type="button" onClick={() => void resource.reload()}>
            Try again
          </button>
        </p>
      )}
      {data !== null && children(data)}
      {data === null && error === null && <p class={styles.muted}>Loading…</p>}
    </>
  )
}
