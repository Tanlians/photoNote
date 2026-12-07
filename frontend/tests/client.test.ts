import { describe, expect, it } from 'vitest'
import { ApiError, unwrapEnvelope } from '@/api/client'

describe('unwrapEnvelope', () => {
  it('returns data for a successful envelope', () => {
    const data = unwrapEnvelope<{ note: { id: number } }>({
      code: 0,
      message: 'ok',
      data: { note: { id: 7 } },
      request_id: 'req-1',
    })
    expect(data.note.id).toBe(7)
  })

  it('throws a typed error for a failed envelope', () => {
    expect.assertions(4)
    try {
      unwrapEnvelope({
        code: 409,
        message: 'username already exists',
        data: null,
        request_id: 'req-2',
      })
    } catch (error) {
      expect(error).toBeInstanceOf(ApiError)
      const apiError = error as ApiError
      expect(apiError.code).toBe(409)
      expect(apiError.message).toBe('username already exists')
      expect(apiError.requestId).toBe('req-2')
    }
  })

  it('rejects payloads that are not envelopes', () => {
    expect(() => unwrapEnvelope(null)).toThrow(ApiError)
    expect(() => unwrapEnvelope('<html>')).toThrow(ApiError)
    expect(() => unwrapEnvelope({ data: {} })).toThrow(ApiError)
  })
})
