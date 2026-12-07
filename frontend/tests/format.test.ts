import { describe, expect, it } from 'vitest'
import { excerpt, initials } from '@/utils/format'

describe('format helpers', () => {
  it('collapses whitespace and truncates long text', () => {
    expect(excerpt('  第一行\n\n第二行  ', 20)).toBe('第一行 第二行')
    expect(excerpt('abcdefghij', 4)).toBe('abcd…')
  })

  it('does not append an ellipsis to short text', () => {
    expect(excerpt('短文本', 20)).toBe('短文本')
  })

  it('falls back to a placeholder for empty names', () => {
    expect(initials('  ')).toBe('?')
    expect(initials('alice')).toBe('A')
  })
})
