import { reactive } from 'vue'
import { defineStore } from 'pinia'
import { getImage } from '@/api/media'
import type { Media } from '@/api/types'

export const useMediaStore = defineStore('media', () => {
  const media = reactive<Record<number, Media>>({})
  const pending = new Map<number, Promise<Media | null>>()

  async function ensure(mediaId: number): Promise<Media | null> {
    if (media[mediaId]) return media[mediaId]
    const inflight = pending.get(mediaId)
    if (inflight) return inflight
    const request = getImage(mediaId)
      .then((image) => {
        media[mediaId] = image
        return image
      })
      .catch(() => null)
      .finally(() => pending.delete(mediaId))
    pending.set(mediaId, request)
    return request
  }

  function url(mediaId: number): string {
    return media[mediaId]?.url || ''
  }

  return { media, ensure, url }
})
