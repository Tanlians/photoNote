<script setup lang="ts">
import { computed, nextTick, onMounted, ref } from 'vue'
import { onBeforeRouteLeave, useRoute, useRouter } from 'vue-router'
import RankingEntry from '@/components/RankingEntry.vue'
import StatePanel from '@/components/StatePanel.vue'
import { listRankingPage } from '@/api/notes'
import type { RankedNote, RankingSort } from '@/api/types'
import { errorMessage } from '@/utils/format'

const PAGE_SIZE = 20
const MAX_RESTORE_PAGES = 10
const SCROLL_KEY = 'imagenote.rankings.scroll'
const PAGES_KEY = 'imagenote.rankings.pages'
const SORT_KEY = 'imagenote.rankings.sort'

const route = useRoute()
const router = useRouter()

function sortFromQuery(value: unknown): RankingSort | null {
  if (value === 'likes') return 'likes'
  if (value === 'views') return 'views'
  return null
}

function readSavedSort(): RankingSort | null {
  try {
    return sortFromQuery(sessionStorage.getItem(SORT_KEY))
  } catch {
    return null
  }
}

function readSavedNumber(key: string): number {
  try {
    const value = Number(sessionStorage.getItem(key))
    return Number.isFinite(value) && value > 0 ? value : 0
  } catch {
    return 0
  }
}

function readSavedPages(): number {
  return Math.min(Math.max(1, Math.round(readSavedNumber(PAGES_KEY))), MAX_RESTORE_PAGES)
}

function saveEntryPoint(): void {
  try {
    sessionStorage.setItem(SCROLL_KEY, String(Math.round(window.scrollY)))
    sessionStorage.setItem(PAGES_KEY, String(loadedPages))
    sessionStorage.setItem(SORT_KEY, sort.value)
  } catch {
    // Position restoration is an enhancement; storage may be unavailable.
  }
}

async function restoreScroll(): Promise<void> {
  const savedScroll = readSavedNumber(SCROLL_KEY)
  if (savedScroll === 0) return
  await nextTick()
  window.requestAnimationFrame(() => {
    window.requestAnimationFrame(() => {
      window.scrollTo({ top: savedScroll, left: 0, behavior: 'auto' })
    })
  })
}

const querySort = sortFromQuery(route.query.sort)
const savedSort = readSavedSort()
const restoreSavedEntry = querySort === null || querySort === savedSort
const sort = ref<RankingSort>(querySort ?? savedSort ?? 'likes')
const items = ref<RankedNote[]>([])
const cursor = ref<string | null>(null)
const loading = ref(true)
const loadingMore = ref(false)
const error = ref('')
let loadRequest = 0
let loadedPages = 1

const heading = computed(() => (sort.value === 'likes' ? '点赞总榜' : '浏览总榜'))
const description = computed(() =>
  sort.value === 'likes'
    ? '按照点赞数从高到低排序，同分时优先展示更新的笔记。'
    : '按照浏览数从高到低排序，同分时优先展示更新的笔记。',
)

async function load(reset = false): Promise<void> {
  const requestId = ++loadRequest
  if (reset) {
    loading.value = true
    loadingMore.value = false
    error.value = ''
    items.value = []
    cursor.value = null
  } else {
    loadingMore.value = true
    error.value = ''
  }
  try {
    const page = await listRankingPage(
      sort.value,
      reset ? undefined : cursor.value ?? undefined,
      PAGE_SIZE,
    )
    if (requestId !== loadRequest) return
    items.value = reset ? page.items : [...items.value, ...page.items]
    cursor.value = page.next_cursor
    loadedPages = reset ? 1 : loadedPages + 1
  } catch (cause) {
    if (requestId !== loadRequest) return
    error.value = errorMessage(cause)
  } finally {
    if (requestId === loadRequest) {
      loading.value = false
      loadingMore.value = false
    }
  }
}

async function selectSort(next: RankingSort): Promise<void> {
  if (sort.value === next) return
  sort.value = next
  const query = { ...route.query, sort: next }
  void router.replace({ name: 'rankings', query })
  await load(true)
}

async function initialize(): Promise<void> {
  const targetPages = restoreSavedEntry ? readSavedPages() : 1
  await load(true)
  for (let page = 1; page < targetPages; ++page) {
    if (!cursor.value || error.value) break
    await load(false)
  }
  if (restoreSavedEntry) await restoreScroll()
}

onBeforeRouteLeave(() => {
  saveEntryPoint()
})

onMounted(() => {
  void initialize()
})
</script>

<template>
  <section class="ranking-page">
    <RouterLink class="back-link" :to="{ name: 'home' }">← 返回首页</RouterLink>

    <header class="ranking-page-hero">
      <div class="ranking-page-copy">
        <span class="eyebrow">COMMUNITY RANKING</span>
        <h1>{{ heading }}</h1>
        <p>{{ description }}</p>
      </div>
      <div class="ranking-page-actions">
        <div class="ranking-tabs" role="tablist" aria-label="榜单排序">
          <button
            class="ranking-tab"
            :class="{ active: sort === 'likes' }"
            type="button"
            role="tab"
            :aria-selected="sort === 'likes'"
            @click="selectSort('likes')"
          >
            ♥ 点赞榜
          </button>
          <button
            class="ranking-tab"
            :class="{ active: sort === 'views' }"
            type="button"
            role="tab"
            :aria-selected="sort === 'views'"
            @click="selectSort('views')"
          >
            ◉ 浏览榜
          </button>
        </div>
        <span class="ranking-page-count">已加载 {{ items.length }} 篇</span>
      </div>
    </header>

    <StatePanel
      :loading="loading && items.length === 0"
      :error="items.length === 0 ? error : ''"
      :empty="!loading && !error && items.length === 0"
      empty-title="榜单还在等待第一批笔记"
      empty-text="发布带图片的笔记，让点赞和浏览把它送上榜单。"
      @retry="load(true)"
    />

    <div v-if="items.length > 0" class="ranking-feed">
      <RankingEntry
        v-for="(note, index) in items"
        :key="note.id"
        :note="note"
        :rank="index + 1"
      />
    </div>

    <p v-if="items.length > 0 && error" class="form-error" role="alert">{{ error }}</p>

    <div v-if="items.length > 0" class="load-more">
      <button
        v-if="cursor"
        class="button ghost"
        type="button"
        :disabled="loadingMore"
        @click="load(false)"
      >
        {{ loadingMore ? '加载中…' : '加载更多' }}
      </button>
      <span v-else class="muted">已经看到榜单底部了</span>
    </div>
  </section>
</template>
