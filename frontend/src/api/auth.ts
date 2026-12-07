import { request } from './client'
import type { LoginResult, User } from './types'

export interface RegisterPayload {
  username: string
  password: string
  display_name: string
}

export interface LoginPayload {
  username: string
  password: string
}

export interface UpdateProfilePayload {
  display_name?: string
  bio?: string
}

export async function register(payload: RegisterPayload): Promise<User> {
  const data = await request<{ user: User }>('/user/register', {
    method: 'POST',
    body: payload,
  })
  return data.user
}

export async function login(payload: LoginPayload): Promise<LoginResult> {
  return request<LoginResult>('/user/login', { method: 'POST', body: payload })
}

export async function logout(): Promise<void> {
  await request<Record<string, never>>('/user/logout', { method: 'POST' })
}

export async function me(): Promise<User> {
  const data = await request<{ user: User }>('/user/me')
  return data.user
}

export async function getUser(userId: number): Promise<User> {
  const data = await request<{ user: User }>(`/users/${userId}`)
  return data.user
}

export async function updateProfile(payload: UpdateProfilePayload): Promise<User> {
  const data = await request<{ user: User }>('/user/profile', {
    method: 'PATCH',
    body: payload,
  })
  return data.user
}
