import type { Media } from '@/api/types'

const MIME_EXTENSIONS: Record<string, string> = {
  'image/jpeg': 'jpg',
  'image/png': 'png',
  'image/gif': 'gif',
  'image/webp': 'webp',
}

export function mediaExtension(mimeType: string): string {
  return MIME_EXTENSIONS[mimeType] ?? 'bin'
}

// Image URLs are generated from the backend's public base URL. In development
// that may be a LAN address while the page is open via localhost, which would
// make a blob fetch cross-origin. Uploads are served on the same origin by
// Vite/Nginx, so use the path for /uploads sources and keep other URLs intact.
export function downloadPath(url: string, origin: string): string {
  try {
    const parsed = new URL(url, origin)
    if (parsed.pathname.startsWith('/uploads/')) {
      return parsed.pathname
    }
  } catch {
    return url
  }
  return url
}

export function mediaDisplayUrl(url: string, origin: string): string {
  return downloadPath(url, origin)
}

export async function downloadMedia(media: Media): Promise<void> {
  const source = downloadPath(media.url, window.location.origin)
  const response = await fetch(source, { credentials: 'omit', cache: 'no-store' })
  if (!response.ok) {
    throw new Error(`图片下载失败（HTTP ${response.status}）`)
  }
  const blob = await response.blob()
  const objectUrl = URL.createObjectURL(blob)
  const anchor = document.createElement('a')
  anchor.href = objectUrl
  anchor.download = `imagenote-${media.id}.${mediaExtension(media.mime_type)}`
  document.body.appendChild(anchor)
  anchor.click()
  anchor.remove()
  window.setTimeout(() => URL.revokeObjectURL(objectUrl), 1000)
}
