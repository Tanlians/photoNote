<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import type { Media } from '@/api/types'
import { useMediaStore } from '@/stores/media'
import { downloadMedia, mediaDisplayUrl } from '@/utils/download'
import { errorMessage } from '@/utils/format'

const props = defineProps<{ mediaIds: number[] }>()
const media = useMediaStore()

const downloadingId = ref<number | null>(null)
const downloadError = ref('')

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

function displayUrl(url: string): string {
  return mediaDisplayUrl(url, window.location.origin)
}

async function download(image: Media): Promise<void> {
  if (downloadingId.value !== null) return
  downloadingId.value = image.id
  downloadError.value = ''
  try {
    await downloadMedia(image)
  } catch (cause) {
    downloadError.value = errorMessage(cause)
  } finally {
    downloadingId.value = null
  }
}
</script>

<template>
  <div v-if="images.length" class="image-grid-wrap">
    <div class="image-grid" :class="`image-grid-${Math.min(images.length, 3)}`">
      <figure v-for="image in images" :key="image.id" class="image-grid-item">
        <img :src="displayUrl(image.url)" :alt="`笔记图片 ${image.id}`" loading="lazy" />
        <button
          class="image-download"
          type="button"
          :disabled="downloadingId !== null"
          @click="download(image)"
        >
          <span aria-hidden="true">↓</span>
          {{ downloadingId === image.id ? '下载中…' : '下载原图' }}
        </button>
      </figure>
    </div>
    <p v-if="downloadError" class="form-error" role="alert">{{ downloadError }}</p>
  </div>
</template>
