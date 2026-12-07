import { request } from './client'
import type { Comment, InteractionSummary, LikeResult, LikeState } from './types'

export async function listComments(noteId: number, limit = 50): Promise<Comment[]> {
  const data = await request<{ items: Comment[] }>(`/notes/${noteId}/comments?limit=${limit}`)
  return data.items
}

export async function addComment(noteId: number, content: string): Promise<Comment> {
  const data = await request<{ comment: Comment }>(`/notes/${noteId}/comments`, {
    method: 'POST',
    body: { content },
  })
  return data.comment
}

export async function deleteComment(commentId: number): Promise<void> {
  await request<Record<string, never>>(`/comments/${commentId}`, { method: 'DELETE' })
}

export async function likeNote(noteId: number): Promise<LikeResult> {
  return request<LikeResult>(`/notes/${noteId}/like`, { method: 'PUT' })
}

export async function unlikeNote(noteId: number): Promise<LikeResult> {
  return request<LikeResult>(`/notes/${noteId}/like`, { method: 'DELETE' })
}

export async function getInteractionSummary(noteId: number): Promise<InteractionSummary> {
  return request<InteractionSummary>(`/notes/${noteId}/interactions`)
}

export async function getLikeState(noteId: number): Promise<LikeState> {
  return request<LikeState>(`/notes/${noteId}/like`)
}
