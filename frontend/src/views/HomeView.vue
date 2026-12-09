<script setup lang="ts">
import { computed, nextTick, onMounted, ref } from 'vue'
import { onBeforeRouteLeave, useRoute, useRouter } from 'vue-router'
import NoteCard from '@/components/NoteCard.vue'
import StatePanel from '@/components/StatePanel.vue'
import { listNotes, listRankings } from '@/api/notes'
import type { Note, RankedNote, RankingSort } from '@/api/types'
import { useAuthStore } from '@/stores/auth'
import { useMediaStore } from '@/stores/media'
import { mediaDisplayUrl } from '@/utils/download'
import { errorMessage, excerpt } from '@/utils/format'

const HOME_SCROLL_KEY = 'imagenote.home.scroll'
const HOME_PAGES_KEY = 'imagenote.home.pages'
const HOME_RANK_KEY = 'imagenote.home.rank'
const MAX_RESTORE_PAGES = 10

const route = useRoute()
const router = useRouter()
const auth = useAuthStore()
const media = useMediaStore()
const notes = ref<Note[]>([])
const cursor = ref<string | null>(null)
const loading = ref(true)
const loadingMore = ref(false)
const error = ref('')
function rankFromQuery(value: unknown): RankingSort | null {
  if (value === 'views') return 'views'
  if (value === 'likes') return 'likes'
  return null
}

function readSavedRank(): RankingSort {
  try {
    return sessionStorage.getItem(HOME_RANK_KEY) === 'views' ? 'views' : 'likes'
  } catch {
    return 'likes'
  }
}

const rankingSort = ref<RankingSort>(
  rankFromQuery(route.query.rank) ?? readSavedRank(),
)
const rankings = ref<RankedNote[]>([])
const rankingLoading = ref(true)
const rankingError = ref('')
let rankingRequest = 0
let loadedPages = 1

const rankingTitle = computed(() =>
  rankingSort.value === 'likes' ? '最多点赞' : '最多浏览',
)

function readSavedNumber(key: string): number {
  try {
    const value = Number(sessionStorage.getItem(key))
    return Number.isFinite(value) && value > 0 ? value : 0
  } catch {
    return 0
  }
}

function saveHomePosition(): void {
  try {
    sessionStorage.setItem(HOME_SCROLL_KEY, String(Math.round(window.scrollY)))
    sessionStorage.setItem(HOME_PAGES_KEY, String(loadedPages))
    sessionStorage.setItem(HOME_RANK_KEY, rankingSort.value)
  } catch {
    // Position restoration is an enhancement; storage may be unavailable.
  }
}

function readSavedPages(): number {
  return Math.min(
    Math.max(1, Math.round(readSavedNumber(HOME_PAGES_KEY))),
    MAX_RESTORE_PAGES,
  )
}

async function restoreHomePosition(): Promise<void> {
  const savedScroll = readSavedNumber(HOME_SCROLL_KEY)
  if (savedScroll === 0) return

  await nextTick()
  window.requestAnimationFrame(() => {
    window.requestAnimationFrame(() => {
      window.scrollTo({ top: savedScroll, left: 0, behavior: 'auto' })
    })
  })
}

function cover(note: RankedNote): string {
  const mediaId = note.media_ids[0]
  if (!mediaId) return ''
  const url = media.url(mediaId)
  return url ? mediaDisplayUrl(url, window.location.origin) : ''
}

async function selectRanking(sort: RankingSort): Promise<void> {
  if (rankingSort.value === sort) return
  const query = { ...route.query }
  if (sort === 'views') {
    query.rank = 'views'
  } else {
    delete query.rank
  }
  void router.replace({ name: 'home', query })
  await loadRankings(sort)
}

async function loadRankings(sort: RankingSort): Promise<void> {
  const requestId = ++rankingRequest
  rankingSort.value = sort
  rankingLoading.value = true
  rankingError.value = ''
  try {
    const items = await listRankings(sort, 6)
    if (requestId !== rankingRequest) return
    rankings.value = items
    for (const note of items) {
      const mediaId = note.media_ids[0]
      if (mediaId) void media.ensure(mediaId)
    }
  } catch (cause) {
    if (requestId !== rankingRequest) return
    rankingError.value = errorMessage(cause)
  } finally {
    if (requestId === rankingRequest) rankingLoading.value = false
  }
}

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
    loadedPages = reset ? 1 : loadedPages + 1
  } catch (cause) {
    error.value = errorMessage(cause)
  } finally {
    loading.value = false
    loadingMore.value = false
  }
}

async function initializeHome(): Promise<void> {
  const targetPages = readSavedPages()
  const rankingPromise = loadRankings(rankingSort.value)
  await load(true)
  for (let page = 1; page < targetPages; ++page) {
    if (!cursor.value || error.value) break
    await load(false)
  }
  await rankingPromise
  await restoreHomePosition()
}

onBeforeRouteLeave(() => {
  saveHomePosition()
})

onMounted(() => {
  void initializeHome()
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

    <section class="ranking-section">
      <div class="section-heading">
        <div>
          <span class="eyebrow">COMMUNITY RANKING</span>
          <h2>{{ rankingTitle }}</h2>
        </div>
        <div class="ranking-actions">
          <div class="ranking-tabs" role="tablist" aria-label="排行方式">
            <button
              class="ranking-tab"
              :class="{ active: rankingSort === 'likes' }"
              type="button"
              role="tab"
              :aria-selected="rankingSort === 'likes'"
              @click="selectRanking('likes')"
            >
              ♥ 点赞
            </button>
            <button
              class="ranking-tab"
              :class="{ active: rankingSort === 'views' }"
              type="button"
              role="tab"
              :aria-selected="rankingSort === 'views'"
              @click="selectRanking('views')"
            >
              ◉ 浏览
            </button>
          </div>
          <RouterLink
            class="ranking-more-link"
            :to="{ name: 'rankings', query: { sort: rankingSort } }"
          >
            查看完整榜单 <span aria-hidden="true">→</span>
          </RouterLink>
        </div>
      </div>

      <StatePanel
        :loading="rankingLoading"
        :error="rankingError"
        :empty="!rankingLoading && !rankingError && rankings.length === 0"
        empty-title="排行还在等待第一批笔记"
        empty-text="发布带图片的笔记，让大家点赞和浏览。"
        @retry="loadRankings(rankingSort)"
      />

      <div v-if="!rankingLoading && rankings.length > 0" class="ranking-list">
        <RouterLink
          v-for="(note, index) in rankings"
          :key="note.id"
          class="ranking-item"
          :to="{ name: 'note', params: { id: note.id } }"
        >
          <span class="ranking-number">{{ String(index + 1).padStart(2, '0') }}</span>
          <span class="ranking-cover">
            <img v-if="cover(note)" :src="cover(note)" :alt="note.title" loading="lazy" />
            <span v-else class="ranking-cover-placeholder">{{ note.title.slice(0, 1) }}</span>
          </span>
          <span class="ranking-body">
            <strong>{{ note.title }}</strong>
            <small class="muted">{{ note.content ? excerpt(note.content, 48) : '图片笔记' }}</small>
            <span class="ranking-metrics">
              <span>♥ {{ note.like_count }}</span>
              <span>◉ {{ note.view_count }}</span>
              <span>✎ {{ note.comment_count }}</span>
            </span>
          </span>
          <span class="ranking-arrow" aria-hidden="true">→</span>
        </RouterLink>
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
