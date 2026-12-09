<script setup lang="ts">
import { computed } from 'vue'
import { useRouter } from 'vue-router'
import { useAuthStore } from '@/stores/auth'
import { initials } from '@/utils/format'

const auth = useAuthStore()
const router = useRouter()

const profileId = computed(() => auth.user?.id)
const displayName = computed(() => auth.user?.display_name || auth.user?.username || '')

async function logout(): Promise<void> {
  await auth.logout()
  await router.push({ name: 'home' })
}
</script>

<template>
  <header class="site-header">
    <RouterLink class="brand" :to="{ name: 'home' }" aria-label="ImageNote 首页">
      <span class="brand-mark">IN</span>
      <span class="brand-text">ImageNote</span>
    </RouterLink>

    <nav class="nav">
      <RouterLink class="nav-link" :to="{ name: 'home' }">发现</RouterLink>
      <RouterLink class="nav-link" :to="{ name: 'rankings' }">榜单</RouterLink>
      <RouterLink v-if="auth.isAuthenticated" class="nav-link" :to="{ name: 'compose' }">
        写笔记
      </RouterLink>
      <RouterLink
        v-if="auth.isAuthenticated && profileId"
        class="nav-link"
        :to="{ name: 'profile', params: { id: profileId } }"
      >
        我的主页
      </RouterLink>
    </nav>

    <div class="header-actions">
      <template v-if="auth.isAuthenticated">
        <span class="user-chip" :title="displayName">
          <span class="avatar avatar-small">{{ initials(displayName) }}</span>
          <span class="user-name">{{ displayName }}</span>
        </span>
        <button class="button ghost small" type="button" @click="logout">退出</button>
      </template>
      <template v-else>
        <RouterLink class="button ghost small" :to="{ name: 'login' }">登录</RouterLink>
        <RouterLink class="button primary small" :to="{ name: 'register' }">注册</RouterLink>
      </template>
    </div>
  </header>
</template>
