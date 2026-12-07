import { computed, ref } from 'vue'
import { defineStore } from 'pinia'
import * as authApi from '@/api/auth'
import { clearToken, getToken, setToken } from '@/api/token'
import type { User } from '@/api/types'

export const useAuthStore = defineStore('auth', () => {
  const token = ref<string | null>(getToken())
  const user = ref<User | null>(null)
  const loading = ref(false)

  const isAuthenticated = computed(() => Boolean(token.value))

  function clearSession(): void {
    clearToken()
    token.value = null
    user.value = null
  }

  async function restore(): Promise<void> {
    if (!token.value) return
    try {
      user.value = await authApi.me()
    } catch {
      clearSession()
    }
  }

  async function login(username: string, password: string): Promise<void> {
    loading.value = true
    try {
      const result = await authApi.login({ username, password })
      setToken(result.token)
      token.value = result.token
      user.value = result.user
    } finally {
      loading.value = false
    }
  }

  async function register(username: string, password: string, displayName: string): Promise<void> {
    loading.value = true
    try {
      await authApi.register({ username, password, display_name: displayName })
      const result = await authApi.login({ username, password })
      setToken(result.token)
      token.value = result.token
      user.value = result.user
    } finally {
      loading.value = false
    }
  }

  async function logout(): Promise<void> {
    try {
      await authApi.logout()
    } finally {
      clearSession()
    }
  }

  async function updateProfile(displayName: string, bio: string): Promise<void> {
    user.value = await authApi.updateProfile({ display_name: displayName, bio })
  }

  return {
    token,
    user,
    loading,
    isAuthenticated,
    restore,
    login,
    register,
    logout,
    updateProfile,
    clearSession,
  }
})
