<script setup lang="ts">
import { computed, watch } from 'vue'
import type { Note } from '@/api/types'
import { useMediaStore } from '@/stores/media'
import { useUsersStore } from '@/stores/users'
import { mediaDisplayUrl } from '@/utils/download'
import { excerpt, formatDate, initials } from '@/utils/format'

const props = defineProps<{ note: Note }>()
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
  <RouterLink class="note-card" :to="{ name: 'note', params: { id: note.id } }">
    <div class="note-cover" :class="{ 'note-cover-text': !coverUrl }">
      <img v-if="coverUrl" :src="coverUrl" :alt="note.title" loading="lazy" />
      <span v-else class="note-cover-placeholder">{{ note.title.slice(0, 1) }}</span>
    </div>
    <div class="note-body">
      <h3 class="note-title">{{ note.title }}</h3>
      <p v-if="note.content" class="note-excerpt">{{ excerpt(note.content) }}</p>
      <div class="note-stats">
        <span>◉ {{ note.view_count }} 浏览</span>
        <span v-if="note.like_count !== undefined">♥ {{ note.like_count }}</span>
        <span v-if="note.comment_count !== undefined">✎ {{ note.comment_count }}</span>
      </div>
      <div class="note-meta">
        <span class="note-author">
          <span class="avatar avatar-tiny">{{ initials(authorName) }}</span>
          {{ authorName }}
        </span>
        <span>{{ formatDate(note.created_at) }}</span>
      </div>
    </div>
  </RouterLink>
</template>
