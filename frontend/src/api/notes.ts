import { request } from './client'
import type { Note, NotePage, RankedNote, RankingPage, RankingSort } from './types'

export interface NotePayload {
  title: string
  content?: string
  media_ids?: number[]
}

function query(params: Record<string, string | number | undefined>): string {
  const search = new URLSearchParams()
  for (const [key, value] of Object.entries(params)) {
    if (value !== undefined && value !== '') search.set(key, String(value))
  }
  const encoded = search.toString()
  return encoded ? `?${encoded}` : ''
}

export async function listNotes(cursor?: string, limit = 12): Promise<NotePage> {
  return request<NotePage>(`/notes${query({ cursor, limit })}`)
}

export async function listUserNotes(
  userId: number,
  cursor?: string,
  limit = 12,
): Promise<NotePage> {
  return request<NotePage>(`/users/${userId}/notes${query({ cursor, limit })}`)
}

export async function getNote(noteId: number): Promise<Note> {
  const data = await request<{ note: Note }>(`/notes/${noteId}`)
  return data.note
}

export async function createNote(payload: NotePayload): Promise<Note> {
  const data = await request<{ note: Note }>('/notes', {
    method: 'POST',
    body: payload,
  })
  return data.note
}

export async function updateNote(noteId: number, payload: NotePayload): Promise<Note> {
  const data = await request<{ note: Note }>(`/notes/${noteId}`, {
    method: 'PATCH',
    body: payload,
  })
  return data.note
}

export async function deleteNote(noteId: number): Promise<void> {
  await request<Record<string, never>>(`/notes/${noteId}`, { method: 'DELETE' })
}

export async function listRankingPage(
  sort: RankingSort,
  cursor?: string,
  limit = 20,
): Promise<RankingPage> {
  return request<RankingPage>(`/rankings${query({ sort, cursor, limit })}`)
}

export async function listRankings(
  sort: RankingSort,
  limit = 10,
): Promise<RankedNote[]> {
  const page = await listRankingPage(sort, undefined, limit)
  return page.items
}
