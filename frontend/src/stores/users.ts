import { reactive } from 'vue'
import { defineStore } from 'pinia'
import { getUser } from '@/api/auth'
import type { User } from '@/api/types'

export const useUsersStore = defineStore('users', () => {
  const users = reactive<Record<number, User>>({})
  const pending = new Map<number, Promise<User | null>>()

  async function ensure(userId: number): Promise<User | null> {
    if (users[userId]) return users[userId]
    const inflight = pending.get(userId)
    if (inflight) return inflight
    const request = getUser(userId)
      .then((user) => {
        users[userId] = user
        return user
      })
      .catch(() => null)
      .finally(() => pending.delete(userId))
    pending.set(userId, request)
    return request
  }

  function displayName(userId: number): string {
    const user = users[userId]
    return user?.display_name || user?.username || `用户 #${userId}`
  }

  return { users, ensure, displayName }
})
