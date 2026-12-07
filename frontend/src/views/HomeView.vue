<script setup lang="ts">
import { onMounted, ref } from 'vue'
import NoteCard from '@/components/NoteCard.vue'
import StatePanel from '@/components/StatePanel.vue'
import { listNotes } from '@/api/notes'
import type { Note } from '@/api/types'
import { useAuthStore } from '@/stores/auth'
import { errorMessage } from '@/utils/format'

const auth = useAuthStore()
const notes = ref<Note[]>([])
const cursor = ref<string | null>(null)
const loading = ref(true)
const loadingMore = ref(false)
const error = ref('')

async function load(reset = false): Promise<void> {
  if (reset) {
    loading.value = true
    error.value = ''
  } else {
    loadingMore.value = true
  }
  try {
    const page = await listNotes(reset ? undefined : cursor.value ?? undefined, 12)
    notes.value = reset ? page.items : [...notes.value, ...page.items]
    cursor.value = page.next_cursor
  } catch (cause) {
    error.value = errorMessage(cause)
  } finally {
    loading.value = false
    loadingMore.value = false
  }
}

onMounted(() => {
  void load(true)
})
</script>

<template>
  <div class="home">
    <section class="hero">
      <div class="hero-copy">
        <span class="eyebrow">IMAGE NOTES · 灵感社区</span>
        <h1>把生活，<br /><em>写成图片笔记。</em></h1>
        <p>用图片记录瞬间，用文字留住感受。发现别人的日常，也分享你的世界。</p>
        <div class="hero-actions">
          <RouterLink
            v-if="auth.isAuthenticated"
            class="button primary"
            :to="{ name: 'compose' }"
          >
            写下第一篇笔记
          </RouterLink>
          <RouterLink v-else class="button primary" :to="{ name: 'register' }">
            开始记录
          </RouterLink>
          <a class="button ghost" href="#latest">看看大家在分享什么</a>
        </div>
      </div>
      <div class="hero-art" aria-hidden="true">
        <div class="hero-card card-one"></div>
        <div class="hero-card card-two"></div>
        <div class="hero-card card-three">
          <span>慢一点，<br />也是一种记录。</span>
        </div>
      </div>
    </section>

    <section id="latest" class="feed-section">
      <div class="section-heading">
        <div>
          <span class="eyebrow">LATEST NOTES</span>
          <h2>最新笔记</h2>
        </div>
        <RouterLink v-if="auth.isAuthenticated" class="text-link" :to="{ name: 'compose' }">
          + 发布笔记
        </RouterLink>
      </div>

      <StatePanel
        :loading="loading"
        :error="error"
        :empty="!loading && !error && notes.length === 0"
        empty-title="还没有笔记"
        empty-text="成为第一个分享生活切片的人吧。"
        @retry="load(true)"
      >
        <RouterLink
          v-if="!loading && !error && notes.length === 0 && auth.isAuthenticated"
          class="button primary"
          :to="{ name: 'compose' }"
        >
          发布第一篇笔记
        </RouterLink>
      </StatePanel>

      <div v-if="!loading && notes.length > 0" class="note-grid">
        <NoteCard v-for="note in notes" :key="note.id" :note="note" />
      </div>

      <div v-if="notes.length > 0" class="load-more">
        <button
          v-if="cursor"
          class="button ghost"
          type="button"
          :disabled="loadingMore"
          @click="load(false)"
        >
          {{ loadingMore ? '加载中…' : '加载更多' }}
        </button>
        <span v-else class="muted">已经看到全部笔记了</span>
        <p v-if="error && notes.length > 0" class="form-error">{{ error }}</p>
      </div>
    </section>
  </div>
</template>
