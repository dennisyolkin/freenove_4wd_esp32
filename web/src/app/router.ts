import { signal } from '@preact/signals'
import { DEFAULT_TAB, isTabId, type TabId } from './tabs'

/*
 * Hash routing: the current tab lives in the URL (#/system), so a reload keeps it, the back
 * button works and a tab can be bookmarked. Changing the hash never reloads the page and needs
 * nothing from the server, which only knows "/".
 *
 * Links just point at the hash (<a href="#/system">); the browser updates location.hash and
 * fires `hashchange`, which updates the signal.
 */

function tabFromHash(): TabId {
  const id = location.hash.replace(/^#\/?/, '') // "#/system" -> "system"
  return isTabId(id) ? id : DEFAULT_TAB
}

export const currentTab = signal<TabId>(tabFromHash())

window.addEventListener('hashchange', () => {
  currentTab.value = tabFromHash()
})

export function tabHref(id: TabId): string {
  return `#/${id}`
}
