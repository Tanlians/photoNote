<script setup lang="ts">
import { ref } from 'vue'
import { useRouter } from 'vue-router'
import { useAuthStore } from '@/stores/auth'
import { errorMessage } from '@/utils/format'

const auth = useAuthStore()
const router = useRouter()

const username = ref('')
const displayName = ref('')
const password = ref('')
const confirm = ref('')
const error = ref('')
const submitting = ref(false)

async function submit(): Promise<void> {
  if (!/^[a-zA-Z0-9_]{3,32}$/.test(username.value.trim())) {
    error.value = '用户名需为 3–32 位字母、数字或下划线'
    return
  }
  if (password.value.length < 8) {
    error.value = '密码至少 8 位'
    return
  }
  if (password.value !== confirm.value) {
    error.value = '两次输入的密码不一致'
    return
  }
  if (!displayName.value.trim()) {
    error.value = '请输入昵称'
    return
  }
  submitting.value = true
  error.value = ''
  try {
    await auth.register(username.value.trim(), password.value, displayName.value.trim())
    await router.push({ name: 'home' })
  } catch (cause) {
    error.value = errorMessage(cause)
  } finally {
    submitting.value = false
  }
}
</script>

<template>
  <section class="auth-page reverse">
    <div class="auth-copy">
      <span class="eyebrow">JOIN IMAGENOTE</span>
      <h1>给日常一个<br />被看见的地方。</h1>
      <p>上传图片，写下片刻，和同好分享你的生活灵感。</p>
      <div class="auth-quote">
        <span>✳</span>
        <p>从一张图片开始，慢慢收集属于你的生活图鉴。</p>
      </div>
    </div>

    <form class="auth-card" @submit.prevent="submit">
      <h2>创建账号</h2>
      <p class="muted">已经有账号？<RouterLink :to="{ name: 'login' }">直接登录</RouterLink></p>

      <label class="field">
        <span>用户名</span>
        <input v-model="username" type="text" autocomplete="username" placeholder="字母、数字、下划线" />
      </label>
      <label class="field">
        <span>昵称</span>
        <input v-model="displayName" type="text" autocomplete="nickname" placeholder="别人看到的名字" />
      </label>
      <label class="field">
        <span>密码</span>
        <input v-model="password" type="password" autocomplete="new-password" placeholder="至少 8 位" />
      </label>
      <label class="field">
        <span>确认密码</span>
        <input v-model="confirm" type="password" autocomplete="new-password" placeholder="再输入一次" />
      </label>

      <p v-if="error" class="form-error" role="alert">{{ error }}</p>
      <button class="button primary full" type="submit" :disabled="submitting">
        {{ submitting ? '创建中…' : '注册并进入' }}
      </button>
    </form>
  </section>
</template>
