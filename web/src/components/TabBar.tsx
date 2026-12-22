import { currentTab, tabHref } from '../app/router'
import { TABS } from '../app/tabs'
import styles from './TabBar.module.css'

/** Tabs at the top on wide screens, a bottom bar on phones (pure CSS, see the module). */
export function TabBar() {
  return (
    <nav class={styles.bar} aria-label="Sections">
      {TABS.map(({ id, label, Icon }) => {
        const active = currentTab.value === id
        return (
          <a
            key={id}
            href={tabHref(id)}
            class={`${styles.tab} ${active ? styles.active : ''}`}
            aria-current={active ? 'page' : undefined}
          >
            <Icon />
            <span>{label}</span>
          </a>
        )
      })}
    </nav>
  )
}
