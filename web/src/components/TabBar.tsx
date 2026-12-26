import { currentTab, tabHref } from '../app/router'
import { TABS } from '../app/tabs'
import styles from './TabBar.module.css'

interface Props {
  /** Hide the bar on a phone held sideways, where height is scarce. */
  saveSpace: boolean
}

/** Tabs at the top on wide screens, a bottom bar on phones (pure CSS, see the module). */
export function TabBar({ saveSpace }: Props) {
  return (
    <nav class={`${styles.bar} ${saveSpace ? styles.saveSpace : ''}`} aria-label="Sections">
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
