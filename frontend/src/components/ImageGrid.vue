<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from 'vue'
import type { Media } from '@/api/types'
import { useMediaStore } from '@/stores/media'
import { downloadMedia, mediaDisplayUrl } from '@/utils/download'
import { errorMessage } from '@/utils/format'

const props = defineProps<{ mediaIds: number[] }>()
const media = useMediaStore()

const downloadingId = ref<number | null>(null)
const downloadError = ref('')
const activeId = ref<number | null>(null)
const closeButton = ref<HTMLButtonElement | null>(null)

const images = computed(() =>
  props.mediaIds
    .map((id) => media.media[id])
    .filter((image): image is Media => Boolean(image)),
)
const activeIndex = computed(() =>
  activeId.value === null
    ? -1
    : images.value.findIndex((image) => image.id === activeId.value),
)
const activeImage = computed(() =>
  activeIndex.value >= 0 ? images.value[activeIndex.value] ?? null : null,
)

watch(
  () => props.mediaIds,
  (ids) => {
    for (const id of ids) void media.ensure(id)
  },
  { immediate: true, deep: true },
)

watch(activeId, (id, previous) => {
  document.body.style.overflow = id === null ? '' : 'hidden'
  if (id !== null && previous === null) {
    void nextTick(() => closeButton.value?.focus())
  }
})

watch(images, (items) => {
  if (activeId.value !== null && !items.some((item) => item.id === activeId.value)) {
    activeId.value = null
  }
})

function displayUrl(url: string): string {
  return mediaDisplayUrl(url, window.location.origin)
}

function openLightbox(image: Media): void {
  downloadError.value = ''
  activeId.value = image.id
}

function closeLightbox(): void {
  activeId.value = null
}

function previousImage(): void {
  stepImage(-1)
}

function nextImage(): void {
  stepImage(1)
}

function stepImage(delta: number): void {
  const count = images.value.length
  if (count === 0) return
  const current = activeIndex.value >= 0 ? activeIndex.value : 0
  const nextIndex = (current + delta + count) % count
  activeId.value = images.value[nextIndex]?.id ?? null
}

function onKeydown(event: KeyboardEvent): void {
  if (activeId.value === null) return
  if (event.key === 'Escape') {
    event.preventDefault()
    closeLightbox()
  } else if (event.key === 'ArrowLeft') {
    event.preventDefault()
    previousImage()
  } else if (event.key === 'ArrowRight') {
    event.preventDefault()
    nextImage()
  }
}

async function download(image: Media | null): Promise<void> {
  if (!image || downloadingId.value !== null) return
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

onMounted(() => {
  window.addEventListener('keydown', onKeydown)
})

onBeforeUnmount(() => {
  window.removeEventListener('keydown', onKeydown)
  document.body.style.overflow = ''
})
</script>

<template>
  <div v-if="images.length" class="image-grid-wrap">
    <div class="image-grid" :class="`image-grid-${Math.min(images.length, 3)}`">
      <figure v-for="(image, index) in images" :key="image.id" class="image-grid-item">
        <button
          class="image-open"
          type="button"
          :aria-label="`查看大图 ${index + 1} / ${images.length}`"
          @click="openLightbox(image)"
        >
          <img :src="displayUrl(image.url)" :alt="`笔记图片 ${image.id}`" loading="lazy" />
        </button>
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

    <Teleport to="body">
      <div
        v-if="activeImage"
        class="lightbox"
        role="dialog"
        aria-modal="true"
        aria-label="图片预览"
        @click.self="closeLightbox"
      >
        <button
          ref="closeButton"
          class="lightbox-close"
          type="button"
          aria-label="关闭预览"
          @click="closeLightbox"
        >
          ×
        </button>
        <button
          v-if="images.length > 1"
          class="lightbox-nav lightbox-prev"
          type="button"
          aria-label="上一张"
          @click="previousImage"
        >
          ←
        </button>
        <figure class="lightbox-stage">
          <img
            class="lightbox-image"
            :src="displayUrl(activeImage.url)"
            :alt="`笔记图片 ${activeImage.id}`"
          />
          <figcaption class="lightbox-caption">
            <span>{{ activeIndex + 1 }} / {{ images.length }}</span>
            <button
              class="lightbox-download"
              type="button"
              :disabled="downloadingId !== null"
              @click="download(activeImage)"
            >
              <span aria-hidden="true">↓</span>
              {{ downloadingId === activeImage.id ? '下载中…' : '下载原图' }}
            </button>
          </figcaption>
          <p v-if="downloadError" class="form-error" role="alert">{{ downloadError }}</p>
        </figure>
        <button
          v-if="images.length > 1"
          class="lightbox-nav lightbox-next"
          type="button"
          aria-label="下一张"
          @click="nextImage"
        >
          →
        </button>
      </div>
    </Teleport>
  </div>
</template>
