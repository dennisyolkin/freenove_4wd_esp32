import { readFile, writeFile } from 'node:fs/promises'
import { Agent, type ClientRequest, type IncomingMessage } from 'node:http'
import { join } from 'node:path'
import { gzip } from 'node:zlib'
import { promisify } from 'node:util'
import preact from '@preact/preset-vite'
import { defineConfig, type Plugin } from 'vite'
import { viteSingleFile } from 'vite-plugin-singlefile'

/** Car address used by the dev server proxy. Override with e.g. `CAR_URL=http://192.168.1.42 npm run dev`. */
const carUrl = process.env.CAR_URL ?? 'http://minicar.local'
const carOrigin = new URL(carUrl).origin

/**
 * Writes a gzipped copy of index.html next to it after the build.
 * The firmware embeds index.html.gz and serves it with `Content-Encoding: gzip`.
 */
function gzipIndexHtml(): Plugin {
  let outDir = 'dist'
  return {
    name: 'minicar:gzip-index-html',
    apply: 'build',
    configResolved(config) {
      outDir = config.build.outDir
    },
    async closeBundle() {
      const html = await readFile(join(outDir, 'index.html'))
      const compressed = await promisify(gzip)(html, { level: 9 })
      await writeFile(join(outDir, 'index.html.gz'), compressed)
      console.log(`index.html: ${html.length} B -> index.html.gz: ${compressed.length} B`)
    },
  }
}

// https://vite.dev/config/
export default defineConfig({
  plugins: [
    preact(),
    // Inline all JS and CSS into index.html: one request per page load, one file to embed.
    viteSingleFile(),
    gzipIndexHtml(),
  ],
  server: {
    // During `npm run dev`, forward API calls to the real car.
    proxy: {
      '/api': {
        target: carUrl,
        changeOrigin: true,
        ws: true, // the drive WebSocket too
        // The car refuses commands from other websites (Origin header), and this dev page counts as
        // one. So name the car as the origin, but only for requests from the dev page itself.
        configure(proxy) {
          const nameCarAsOrigin = (toCar: ClientRequest, { headers }: IncomingMessage) => {
            if (headers.origin === `http://${headers.host}`) toCar.setHeader('Origin', carOrigin)
          }
          proxy.on('proxyReq', nameCarAsOrigin)
          proxy.on('proxyReqWs', nameCarAsOrigin)
        },
        // Reuse one connection (keepAlive) over IPv4 (family 4). Otherwise every request resolves
        // minicar.local again via mDNS and tries its IPv6 link-local address first, which adds
        // ~0.5 s per request and makes the UI's link indicator meaningless.
        agent: new Agent({ keepAlive: true, family: 4 }),
      },
    },
  },
})
