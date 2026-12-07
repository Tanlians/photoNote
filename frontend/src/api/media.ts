import { request, upload } from './client'
import type { Media } from './types'

export async function uploadImage(
  file: File,
  onProgress?: (percent: number) => void,
): Promise<Media> {
  const form = new FormData()
  form.append('file', file, file.name)
  const data = await upload<{ image: Media }>('/images/upload', form, onProgress)
  return data.image
}

export async function getImage(mediaId: number): Promise<Media> {
  const data = await request<{ image: Media }>(`/images/${mediaId}`)
  return data.image
}

export async function deleteImage(mediaId: number): Promise<void> {
  await request<Record<string, never>>(`/images/${mediaId}`, { method: 'DELETE' })
}
