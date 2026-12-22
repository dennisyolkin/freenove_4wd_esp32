import type { ComponentChildren } from 'preact'
import styles from './DetailList.module.css'

/** Two columns of label and value; fill it with <Detail> rows. */
export function DetailList({ children }: { children: ComponentChildren }) {
  return <dl class={styles.list}>{children}</dl>
}

interface DetailProps {
  label: string
  /** Fixed-width font, for versions and addresses. */
  mono?: boolean
  children: ComponentChildren
}

export function Detail({ label, mono, children }: DetailProps) {
  return (
    <>
      <dt>{label}</dt>
      <dd class={mono ? styles.mono : undefined}>{children}</dd>
    </>
  )
}
