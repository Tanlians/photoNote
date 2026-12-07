const TOKEN_KEY = 'imagenote.token'

export function getToken(): string | null {
  if (typeof window === 'undefined') return null
  try {
    return window.sessionStorage.getItem(TOKEN_KEY)
  } catch {
    return null
  }
}

export function setToken(token: string): void {
  if (typeof window === 'undefined') return
  try {
    window.sessionStorage.setItem(TOKEN_KEY, token)
  } catch {
    // Storage can be disabled by the browser; the app still works in memory.
  }
}

export function clearToken(): void {
  if (typeof window === 'undefined') return
  try {
    window.sessionStorage.removeItem(TOKEN_KEY)
  } catch {
    // Ignore storage failures.
  }
}
