<script setup lang="ts">
import { computed, watch } from 'vue'
import type { RankedNote } from '@/api/types'
import { useMediaStore } from '@/stores/media'
import { useUsersStore } from '@/stores/users'
import { mediaDisplayUrl } from '@/utils/download'
import { excerpt, formatDate, initials } from '@/utils/format'

const props = defineProps<{
  note: RankedNote
  rank: number
}>()

const users = useUsersStore()
const media = useMediaStore()

const firstMediaId = computed(() => props.note.media_ids[0])
const coverUrl = computed(() => {
  const url = firstMediaId.value ? media.url(firstMediaId.value) : ''
  return url ? mediaDisplayUrl(url, window.location.origin) : ''
})
const authorName = computed(() => users.displayName(props.note.author_user_id))

watch(
  () => [props.note.author_user_id, firstMediaId.value] as const,
  ([authorId, mediaId]) => {
    void users.ensure(authorId)
    if (mediaId) void media.ensure(mediaId)
  },
  { immediate: true },
)
</script>

<template>
  <RouterLink
    class="ranking-entry"
    :class="{ 'is-top': rank <= 3 }"
    :to="{ name: 'note', params: { id: note.id } }"
  >
    <span class="ranking-entry-rank">{{ String(rank).padStart(2, '0') }}</span>
    <div class="ranking-entry-cover">
      <img v-if="coverUrl" :src="coverUrl" :alt="note.title" loading="lazy" />
      <span v-else class="ranking-entry-placeholder">{{ note.title.slice(0, 1) }}</span>
    </div>
    <div class="ranking-entry-body">
      <div class="ranking-entry-title-row">
        <h2 class="ranking-entry-title">{{ note.title }}</h2>
        <span class="ranking-entry-like-badge">♥ {{ note.like_count }}</span>
      </div>
      <p v-if="note.content" class="ranking-entry-excerpt">
        {{ excerpt(note.content, 180) }}
      </p>
      <div class="ranking-entry-footer">
        <span class="ranking-entry-author">
          <span class="avatar avatar-tiny">{{ initials(authorName) }}</span>
          {{ authorName }}
        </span>
        <span>{{ formatDate(note.created_at) }}</span>
        <span class="ranking-entry-stats">
          <span>◉ {{ note.view_count }}</span>
          <span>♥ {{ note.like_count }}</span>
          <span>✎ {{ note.comment_count }}</span>
        </span>
      </div>
    </div>
    <span class="ranking-entry-arrow" aria-hidden="true">→</span>
  </RouterLink>
</template>
