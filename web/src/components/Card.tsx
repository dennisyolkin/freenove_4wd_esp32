import type { ComponentChildren } from 'preact'
import { linkState } from '../state/link'
import styles from './Card.module.css'

/** One panel of a tab. Dimmed while the car doesn't answer, since its data is then stale. */
export function Card({ title, children }: { title: string; children: ComponentChildren }) {
  const stale = linkState.value === 'offline'
  return (
    <section class={`${styles.card} ${stale ? styles.stale : ''}`}>
      <h2 class={styles.title}>{title}</h2>
      {children}
    </section>
  )
}

/** Responsive grid of cards: as many 300px+ columns as fit, one column on phones. */
export function CardGrid({ children }: { children: ComponentChildren }) {
  return <div class={styles.grid}>{children}</div>
}
