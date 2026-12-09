<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import ImageGrid from '@/components/ImageGrid.vue'
import StatePanel from '@/components/StatePanel.vue'
import { deleteNote, getNote } from '@/api/notes'
import {
  addComment,
  deleteComment,
  getInteractionSummary,
  getLikeState,
  likeNote,
  listComments,
  unlikeNote,
} from '@/api/interactions'
import type { Comment, InteractionSummary, Note, User } from '@/api/types'
import { useAuthStore } from '@/stores/auth'
import { useUsersStore } from '@/stores/users'
import { errorMessage, formatDate, initials } from '@/utils/format'

const route = useRoute()
const router = useRouter()
const auth = useAuthStore()
const users = useUsersStore()

const note = ref<Note | null>(null)
const author = ref<User | null>(null)
const comments = ref<Comment[]>([])
const summary = ref<InteractionSummary>({ like_count: 0, comment_count: 0 })
const liked = ref(false)
const loading = ref(true)
const error = ref('')
const actionError = ref('')
const likeBusy = ref(false)
const commentText = ref('')
const commentBusy = ref(false)
const commentError = ref('')

const noteId = computed(() => Number(route.params.id))
const isOwner = computed(
  () => Boolean(auth.user && note.value && auth.user.id === note.value.author_user_id),
)
const authorName = computed(() => users.displayName(note.value?.author_user_id ?? 0))

async function load(): Promise<void> {
  if (!Number.isFinite(noteId.value) || noteId.value <= 0) {
    error.value = '笔记不存在'
    loading.value = false
    return
  }
  loading.value = true
  error.value = ''
  actionError.value = ''
  try {
    note.value = await getNote(noteId.value)
    author.value = await users.ensure(note.value.author_user_id)
    const [commentItems, interactionSummary] = await Promise.all([
      listComments(noteId.value),
      getInteractionSummary(noteId.value),
    ])
    comments.value = commentItems
    summary.value = interactionSummary
    for (const comment of comments.value) void users.ensure(comment.author_user_id)
    if (auth.isAuthenticated) {
      try {
        const state = await getLikeState(noteId.value)
        liked.value = state.liked
        summary.value.like_count = state.like_count
      } catch {
        liked.value = false
      }
    }
  } catch (cause) {
    error.value = errorMessage(cause)
  } finally {
    loading.value = false
  }
}

async function toggleLike(): Promise<void> {
  if (!auth.isAuthenticated) {
    await router.push({ name: 'login', query: { redirect: route.fullPath } })
    return
  }
  if (!note.value || likeBusy.value) return
  likeBusy.value = true
  try {
    const result = liked.value ? await unlikeNote(note.value.id) : await likeNote(note.value.id)
    liked.value = result.liked
    summary.value.like_count = result.like_count
    actionError.value = ''
  } catch (cause) {
    actionError.value = errorMessage(cause)
  } finally {
    likeBusy.value = false
  }
}

async function submitComment(): Promise<void> {
  if (!auth.isAuthenticated) {
    await router.push({ name: 'login', query: { redirect: route.fullPath } })
    return
  }
  const content = commentText.value.trim()
  if (!content || !note.value) return
  commentBusy.value = true
  commentError.value = ''
  try {
    const comment = await addComment(note.value.id, content)
    comments.value.push(comment)
    commentText.value = ''
    summary.value.comment_count += 1
    void users.ensure(comment.author_user_id)
  } catch (cause) {
    commentError.value = errorMessage(cause)
  } finally {
    commentBusy.value = false
  }
}

async function removeComment(comment: Comment): Promise<void> {
  if (!window.confirm('删除这条评论？')) return
  try {
    await deleteComment(comment.id)
    comments.value = comments.value.filter((item) => item.id !== comment.id)
    summary.value.comment_count = Math.max(0, summary.value.comment_count - 1)
  } catch (cause) {
    commentError.value = errorMessage(cause)
  }
}

async function removeNote(): Promise<void> {
  if (!note.value || !window.confirm('删除这篇笔记？删除后无法恢复。')) return
  try {
    await deleteNote(note.value.id)
    await router.push({ name: 'home' })
  } catch (cause) {
    actionError.value = errorMessage(cause)
  }
}

onMounted(() => {
  void load()
})
</script>

<template>
  <section class="detail-page">
    <RouterLink class="back-link" :to="{ name: 'home' }">← 返回发现</RouterLink>

    <StatePanel :loading="loading" :error="error" @retry="load" />

    <article v-if="!loading && note" class="note-detail">
      <header class="note-detail-header">
        <span class="eyebrow">IMAGE NOTE</span>
        <h1>{{ note.title }}</h1>
        <div class="note-byline">
          <RouterLink
            class="author-link"
            :to="{ name: 'profile', params: { id: note.author_user_id } }"
          >
            <span class="avatar">{{ initials(authorName) }}</span>
            <span>
              <strong>{{ authorName }}</strong>
              <small>{{ formatDate(note.created_at) }}</small>
            </span>
          </RouterLink>
          <div v-if="isOwner" class="owner-actions">
            <RouterLink
              class="button ghost small"
              :to="{ name: 'edit-note', params: { id: note.id } }"
            >
              编辑
            </RouterLink>
            <button class="button danger small" type="button" @click="removeNote">删除</button>
          </div>
        </div>
      </header>

      <ImageGrid :media-ids="note.media_ids" />

      <div v-if="note.content" class="note-content">{{ note.content }}</div>

      <div class="detail-actions">
        <button
          class="like-button"
          :class="{ active: liked }"
          type="button"
          :disabled="likeBusy"
          @click="toggleLike"
        >
          <span aria-hidden="true">{{ liked ? '♥' : '♡' }}</span>
          {{ liked ? '已喜欢' : '喜欢' }}
          <strong>{{ summary.like_count }}</strong>
        </button>
        <span class="comment-count">{{ summary.comment_count }} 条评论</span>
        <span class="view-count">{{ note.view_count }} 次浏览</span>
      </div>
      <p v-if="actionError" class="form-error" role="alert">{{ actionError }}</p>

      <section class="comments-section">
        <h2>评论</h2>

        <form v-if="auth.isAuthenticated" class="comment-form" @submit.prevent="submitComment">
          <textarea
            v-model="commentText"
            rows="3"
            maxlength="1000"
            placeholder="写下你的想法…"
          ></textarea>
          <div class="comment-form-actions">
            <span class="muted">{{ commentText.length }}/1000</span>
            <button class="button primary small" type="submit" :disabled="commentBusy || !commentText.trim()">
              {{ commentBusy ? '发送中…' : '发表评论' }}
            </button>
          </div>
          <p v-if="commentError" class="form-error">{{ commentError }}</p>
        </form>
        <p v-else class="login-prompt">
          <RouterLink :to="{ name: 'login', query: { redirect: route.fullPath } }">登录</RouterLink>
          后参与评论。
        </p>

        <p v-if="comments.length === 0" class="muted comment-empty">还没有评论，来坐第一排。</p>
        <ul v-else class="comment-list">
          <li v-for="comment in comments" :key="comment.id" class="comment-item">
            <span class="avatar avatar-small">{{ initials(users.displayName(comment.author_user_id)) }}</span>
            <div class="comment-body">
              <div class="comment-head">
                <strong>{{ users.displayName(comment.author_user_id) }}</strong>
                <span>{{ formatDate(comment.created_at) }}</span>
                <button
                  v-if="auth.user?.id === comment.author_user_id"
                  class="text-button"
                  type="button"
                  @click="removeComment(comment)"
                >
                  删除
                </button>
              </div>
              <p>{{ comment.content }}</p>
            </div>
          </li>
        </ul>
      </section>
    </article>
  </section>
</template>
