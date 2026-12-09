export interface User {
  id: number
  username: string
  display_name: string
  bio: string
  created_at: string
}

export interface Media {
  id: number
  url: string
  mime_type: string
  size_bytes: number
  created_at: string
}

export interface Note {
  id: number
  author_user_id: number
  title: string
  content: string
  media_ids: number[]
  view_count: number
  like_count?: number
  comment_count?: number
  created_at: string
  updated_at: string
}

export interface RankedNote extends Note {
  like_count: number
  comment_count: number
}

export type RankingSort = 'likes' | 'views'

export interface RankingPage {
  sort: RankingSort
  items: RankedNote[]
  next_cursor: string | null
}

export interface Comment {
  id: number
  note_id: number
  author_user_id: number
  content: string
  created_at: string
}

export interface NotePage {
  items: Note[]
  next_cursor: string | null
}

export interface LoginResult {
  token: string
  expires_at: string
  user: User
}

export interface LikeResult {
  liked: boolean
  like_count: number
}

export interface LikeState {
  liked: boolean
  like_count: number
}

export interface InteractionSummary {
  like_count: number
  comment_count: number
}
