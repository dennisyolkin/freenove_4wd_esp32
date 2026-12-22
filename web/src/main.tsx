import { render } from 'preact'
import { App } from './app/App'
import './styles/global.css'

const root = document.getElementById('app')
if (!root) {
  throw new Error('#app element not found in index.html')
}

render(<App />, root)
