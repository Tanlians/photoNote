<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import { useRoute } from 'vue-router'
import NoteCard from '@/components/NoteCard.vue'
import StatePanel from '@/components/StatePanel.vue'
import { getUser } from '@/api/auth'
import { listUserNotes } from '@/api/notes'
import type { Note, User } from '@/api/types'
import { useAuthStore } from '@/stores/auth'
import { errorMessage, formatDate, initials } from '@/utils/format'

const route = useRoute()
const auth = useAuthStore()

const profile = ref<User | null>(null)
const notes = ref<Note[]>([])
const cursor = ref<string | null>(null)
const loading = ref(true)
const notesLoading = ref(false)
const error = ref('')
const notesError = ref('')
const editing = ref(false)
const editName = ref('')
const editBio = ref('')
const saving = ref(false)
const saveError = ref('')

const userId = computed(() => Number(route.params.id))
const isOwnProfile = computed(() => Boolean(auth.user && auth.user.id === userId.value))
const displayName = computed(() => profile.value?.display_name || profile.value?.username || '')
const joined = computed(() => (profile.value ? formatDate(profile.value.created_at) : ''))

async function loadNotes(reset = false): Promise<void> {
  if (!Number.isFinite(userId.value) || userId.value <= 0) return
  notesError.value = ''
  notesLoading.value = true
  if (reset) {
    notes.value = []
    cursor.value = null
  }
  try {
    const page = await listUserNotes(userId.value, reset ? undefined : cursor.value ?? undefined, 12)
    notes.value = reset ? page.items : [...notes.value, ...page.items]
    cursor.value = page.next_cursor
  } catch (cause) {
    notesError.value = errorMessage(cause)
  } finally {
    notesLoading.value = false
  }
}

async function load(): Promise<void> {
  if (!Number.isFinite(userId.value) || userId.value <= 0) {
    error.value = '用户不存在'
    loading.value = false
    return
  }
  loading.value = true
  error.value = ''
  try {
    profile.value = await getUser(userId.value)
    editName.value = profile.value.display_name
    editBio.value = profile.value.bio
    await loadNotes(true)
  } catch (cause) {
    error.value = errorMessage(cause)
  } finally {
    loading.value = false
  }
}

function startEdit(): void {
  if (!profile.value) return
  editName.value = profile.value.display_name
  editBio.value = profile.value.bio
  saveError.value = ''
  editing.value = true
}

async function saveProfile(): Promise<void> {
  if (!editName.value.trim()) {
    saveError.value = '昵称不能为空'
    return
  }
  saving.value = true
  saveError.value = ''
  try {
    await auth.updateProfile(editName.value.trim(), editBio.value)
    if (auth.user) profile.value = auth.user
    editing.value = false
  } catch (cause) {
    saveError.value = errorMessage(cause)
  } finally {
    saving.value = false
  }
}

onMounted(() => {
  void load()
})
</script>

<template>
  <section class="profile-page">
    <StatePanel :loading="loading" :error="error" @retry="load" />

    <template v-if="!loading && profile">
      <header class="profile-hero">
        <div class="profile-avatar">{{ initials(displayName) }}</div>
        <div class="profile-info">
          <span class="eyebrow">IMAGE NOTE CREATOR</span>
          <h1>{{ displayName }}</h1>
          <p class="profile-username">@{{ profile.username }}</p>
          <p v-if="profile.bio" class="profile-bio">{{ profile.bio }}</p>
          <p class="profile-joined">加入于 {{ joined }}</p>
        </div>
        <div v-if="isOwnProfile" class="profile-actions">
          <RouterLink class="button primary small" :to="{ name: 'compose' }">写笔记</RouterLink>
          <button class="button ghost small" type="button" @click="startEdit">编辑资料</button>
        </div>
      </header>

      <form v-if="editing" class="profile-edit" @submit.prevent="saveProfile">
        <label class="field">
          <span>昵称</span>
          <input v-model="editName" maxlength="64" />
        </label>
        <label class="field">
          <span>简介</span>
          <textarea v-model="editBio" rows="3" maxlength="500"></textarea>
        </label>
        <p v-if="saveError" class="form-error">{{ saveError }}</p>
        <div class="composer-actions">
          <button class="button ghost small" type="button" @click="editing = false">取消</button>
          <button class="button primary small" type="submit" :disabled="saving">
            {{ saving ? '保存中…' : '保存资料' }}
          </button>
        </div>
      </form>

      <section class="profile-notes">
        <div class="section-heading">
          <div>
            <span class="eyebrow">NOTES</span>
            <h2>{{ isOwnProfile ? '我的笔记' : 'TA 的笔记' }}</h2>
          </div>
        </div>

        <StatePanel
          :loading="notesLoading && notes.length === 0"
          :error="notes.length === 0 ? notesError : ''"
          :empty="!notesLoading && !notesError && notes.length === 0"
          empty-title="还没有笔记"
          :empty-text="isOwnProfile ? '发布第一篇笔记，留下第一个生活切片。' : 'TA 还没有发布笔记。'"
          @retry="loadNotes(true)"
        />

        <div v-if="notes.length > 0" class="note-grid">
          <NoteCard v-for="note in notes" :key="note.id" :note="note" />
        </div>

        <p v-if="notes.length > 0 && notesError" class="form-error">{{ notesError }}</p>

        <div v-if="notes.length > 0 && cursor" class="load-more">
          <button class="button ghost" type="button" :disabled="notesLoading" @click="loadNotes(false)">
            {{ notesLoading ? '加载中…' : '加载更多' }}
          </button>
        </div>
      </section>
    </template>
  </section>
</template>
