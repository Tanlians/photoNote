<script setup lang="ts">
import { computed, watch } from 'vue'
import type { Media } from '@/api/types'
import { useMediaStore } from '@/stores/media'

const props = defineProps<{ mediaIds: number[] }>()
const media = useMediaStore()

watch(
  () => props.mediaIds,
  (ids) => {
    for (const id of ids) void media.ensure(id)
  },
  { immediate: true, deep: true },
)

const images = computed(() =>
  props.mediaIds
    .map((id) => media.media[id])
    .filter((image): image is Media => Boolean(image)),
)
</script>

<template>
  <div v-if="images.length" class="image-grid" :class="`image-grid-${Math.min(images.length, 3)}`">
    <img
      v-for="image in images"
      :key="image.id"
      :src="image.url"
      :alt="`笔记图片 ${image.id}`"
      loading="lazy"
    />
  </div>
</template>
