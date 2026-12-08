<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import StatePanel from '@/components/StatePanel.vue'
import { createNote, getNote, updateNote } from '@/api/notes'
import { getImage, uploadImage } from '@/api/media'
import type { Media } from '@/api/types'
import { mediaDisplayUrl } from '@/utils/download'
import { errorMessage } from '@/utils/format'

const route = useRoute()
const router = useRouter()

const editId = computed(() => {
  const value = Number(route.params.id)
  return Number.isFinite(value) && value > 0 ? value : null
})
const isEdit = computed(() => editId.value !== null)

const title = ref('')
const content = ref('')
const media = ref<Media[]>([])
const loading = ref(false)
const saving = ref(false)
const uploading = ref(false)
const uploadProgress = ref(0)
const error = ref('')
const loadError = ref('')

const canSubmit = computed(() => title.value.trim().length > 0 && !saving.value && !uploading.value)

function displayUrl(url: string): string {
  return mediaDisplayUrl(url, window.location.origin)
}

async function loadExisting(): Promise<void> {
  if (!editId.value) return
  loading.value = true
  loadError.value = ''
  try {
    const note = await getNote(editId.value)
    title.value = note.title
    content.value = note.content
    const images = await Promise.all(note.media_ids.map((id) => getImage(id).catch(() => null)))
    media.value = images.filter((image): image is Media => Boolean(image))
  } catch (cause) {
    loadError.value = errorMessage(cause)
  } finally {
    loading.value = false
  }
}

async function handleFiles(event: Event): Promise<void> {
  const input = event.target as HTMLInputElement
  const files = Array.from(input.files ?? [])
  input.value = ''
  if (!files.length) return

  error.value = ''
  uploading.value = true
  try {
    for (const file of files) {
      if (!['image/jpeg', 'image/png', 'image/gif', 'image/webp'].includes(file.type)) {
        throw new Error(`${file.name} 不是支持的图片格式（JPEG/PNG/GIF/WebP）`)
      }
      if (file.size > 10 * 1024 * 1024) {
        throw new Error(`${file.name} 超过 10 MB`)
      }
      uploadProgress.value = 0
      const image = await uploadImage(file, (percent) => {
        uploadProgress.value = percent
      })
      media.value.push(image)
    }
  } catch (cause) {
    error.value = errorMessage(cause)
  } finally {
    uploading.value = false
    uploadProgress.value = 0
  }
}

function removeMedia(index: number): void {
  media.value.splice(index, 1)
}

async function submit(): Promise<void> {
  if (!title.value.trim()) {
    error.value = '请填写标题'
    return
  }
  saving.value = true
  error.value = ''
  try {
    const payload = {
      title: title.value.trim(),
      content: content.value,
      media_ids: media.value.map((image) => image.id),
    }
    const note = isEdit.value && editId.value
      ? await updateNote(editId.value, payload)
      : await createNote(payload)
    await router.push({ name: 'note', params: { id: note.id } })
  } catch (cause) {
    error.value = errorMessage(cause)
  } finally {
    saving.value = false
  }
}

onMounted(() => {
  void loadExisting()
})
</script>

<template>
  <section class="composer-page">
    <div class="composer-heading">
      <span class="eyebrow">{{ isEdit ? 'EDIT NOTE' : 'NEW NOTE' }}</span>
      <h1>{{ isEdit ? '编辑这篇笔记' : '写下新的生活切片' }}</h1>
      <p class="muted">图片会先上传到本地存储，发布后通过 Nginx 提供访问。</p>
    </div>

    <StatePanel :loading="loading" :error="loadError" @retry="loadExisting" />

    <form v-if="!loading && !loadError" class="composer-card" @submit.prevent="submit">
      <label class="field">
        <span>标题</span>
        <input v-model="title" type="text" maxlength="120" placeholder="给这个瞬间一个名字" />
      </label>

      <label class="field">
        <span>正文</span>
        <textarea
          v-model="content"
          rows="8"
          maxlength="10000"
          placeholder="写下当时的心情、地点，或者任何想留下的细节…"
        ></textarea>
      </label>

      <div class="field">
        <span>图片（最多 9 张）</span>
        <div class="upload-grid">
          <figure v-for="(image, index) in media" :key="image.id" class="upload-item">
            <img :src="displayUrl(image.url)" :alt="`图片 ${index + 1}`" />
            <button type="button" class="remove-image" @click="removeMedia(index)">×</button>
          </figure>
          <label v-if="media.length < 9" class="upload-add" :class="{ disabled: uploading }">
            <input
              type="file"
              accept="image/jpeg,image/png,image/gif,image/webp"
              multiple
              :disabled="uploading"
              @change="handleFiles"
            />
            <span>{{ uploading ? `${uploadProgress}%` : '+ 添加图片' }}</span>
          </label>
        </div>
      </div>

      <div v-if="uploading" class="upload-progress">
        <span :style="{ width: `${uploadProgress}%` }"></span>
      </div>

      <p v-if="error" class="form-error" role="alert">{{ error }}</p>

      <div class="composer-actions">
        <RouterLink class="button ghost" :to="{ name: 'home' }">取消</RouterLink>
        <button class="button primary" type="submit" :disabled="!canSubmit">
          {{ saving ? '发布中…' : isEdit ? '保存修改' : '发布笔记' }}
        </button>
      </div>
    </form>
  </section>
</template>
