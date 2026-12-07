import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath, URL } from 'node:url'
import type { Plugin } from 'vite'
import { defineConfig } from 'vitest/config'
import vue from '@vitejs/plugin-vue'

const frontendRoot = path.dirname(fileURLToPath(import.meta.url))
const uploadRoot = process.env.IMAGENOTE_UPLOAD_ROOT || path.resolve(frontendRoot, '../var/uploads')

const mimeTypes: Record<string, string> = {
  '.gif': 'image/gif',
  '.jpeg': 'image/jpeg',
  '.jpg': 'image/jpeg',
  '.png': 'image/png',
  '.webp': 'image/webp',
}

// Local-development only: serve LocalFileStorage objects at /uploads/.
// Production uses Nginx (deploy/nginx/imagenote.conf.example).
function localUploads(): Plugin {
  return {
    name: 'imagenote-local-uploads',
    configureServer(server) {
      server.middlewares.use('/uploads', (req, res, next) => {
        if (!req.url || (req.method !== 'GET' && req.method !== 'HEAD')) {
          next()
          return
        }
        const rawPath = decodeURIComponent(req.url.split('?')[0] || '/')
        const relative = rawPath.replace(/^\/+/, '')
        const target = path.resolve(uploadRoot, relative)
        if (!target.startsWith(uploadRoot + path.sep) || !fs.existsSync(target)) {
          res.statusCode = 404
          res.end('not found')
          return
        }
        const stat = fs.statSync(target)
        if (!stat.isFile()) {
          res.statusCode = 404
          res.end('not found')
          return
        }
        res.setHeader('Content-Type', mimeTypes[path.extname(target).toLowerCase()] || 'application/octet-stream')
        res.setHeader('Content-Length', String(stat.size))
        res.setHeader('Cache-Control', 'public, max-age=31536000, immutable')
        if (req.method === 'HEAD') {
          res.end()
          return
        }
        fs.createReadStream(target).pipe(res)
      })
    },
  }
}

export default defineConfig({
  plugins: [vue(), localUploads()],
  resolve: {
    alias: {
      '@': fileURLToPath(new URL('./src', import.meta.url)),
    },
  },
  server: {
    port: 5173,
    proxy: {
      '/api': {
        target: 'http://127.0.0.1:8080',
        changeOrigin: true,
      },
    },
  },
  test: {
    environment: 'node',
  },
})
