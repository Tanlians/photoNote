<script setup lang="ts">
import { ref } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import { useAuthStore } from '@/stores/auth'
import { errorMessage } from '@/utils/format'

const auth = useAuthStore()
const route = useRoute()
const router = useRouter()

const username = ref('')
const password = ref('')
const error = ref('')
const submitting = ref(false)

async function submit(): Promise<void> {
  if (!username.value.trim() || !password.value) {
    error.value = '请输入用户名和密码'
    return
  }
  submitting.value = true
  error.value = ''
  try {
    await auth.login(username.value.trim(), password.value)
    const requested = typeof route.query.redirect === 'string' ? route.query.redirect : ''
    const redirect = requested.startsWith('/') && !requested.startsWith('//') ? requested : '/'
    await router.push(redirect)
  } catch (cause) {
    error.value = errorMessage(cause)
  } finally {
    submitting.value = false
  }
}
</script>

<template>
  <section class="auth-page">
    <div class="auth-copy">
      <span class="eyebrow">WELCOME BACK</span>
      <h1>继续记录<br />你的生活切片。</h1>
      <p>登录后可以发布图片笔记、留下评论，并给喜欢的瞬间点赞。</p>
      <div class="auth-quote">
        <span>“</span>
        <p>每一张图片背后，都有一段值得被写下来的故事。</p>
      </div>
    </div>

    <form class="auth-card" @submit.prevent="submit">
      <h2>登录</h2>
      <p class="muted">还没有账号？<RouterLink :to="{ name: 'register' }">注册一个</RouterLink></p>

      <label class="field">
        <span>用户名</span>
        <input v-model="username" type="text" autocomplete="username" placeholder="yourname" />
      </label>
      <label class="field">
        <span>密码</span>
        <input v-model="password" type="password" autocomplete="current-password" placeholder="至少 8 位" />
      </label>

      <p v-if="error" class="form-error" role="alert">{{ error }}</p>
      <button class="button primary full" type="submit" :disabled="submitting">
        {{ submitting ? '登录中…' : '登录' }}
      </button>
    </form>
  </section>
</template>
