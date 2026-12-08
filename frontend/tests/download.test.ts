import { describe, expect, it } from 'vitest'
import { downloadPath, mediaDisplayUrl, mediaExtension } from '@/utils/download'

describe('download helpers', () => {
  it('maps supported image MIME types to extensions', () => {
    expect(mediaExtension('image/jpeg')).toBe('jpg')
    expect(mediaExtension('image/png')).toBe('png')
    expect(mediaExtension('image/gif')).toBe('gif')
    expect(mediaExtension('image/webp')).toBe('webp')
    expect(mediaExtension('application/octet-stream')).toBe('bin')
  })

  it('normalizes absolute upload URLs to the current origin path', () => {
    expect(
      downloadPath(
        'http://10.8.80.161:5173/uploads/aa/bb/0123456789abcdef0123456789ab',
        'http://127.0.0.1:5173',
      ),
    ).toBe('/uploads/aa/bb/0123456789abcdef0123456789ab')
  })

  it('keeps non-upload URLs unchanged', () => {
    expect(
      downloadPath('https://cdn.example.com/images/photo.png', 'https://photo.example.com'),
    ).toBe('https://cdn.example.com/images/photo.png')
  })

  it('uses the same normalization for display images', () => {
    expect(
      mediaDisplayUrl(
        'http://10.8.80.161:5173/uploads/aa/bb/0123456789abcdef0123456789ab.png',
        'http://127.0.0.1:8088',
      ),
    ).toBe('/uploads/aa/bb/0123456789abcdef0123456789ab.png')
  })
})
