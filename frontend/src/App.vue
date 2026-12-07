<script setup lang="ts">
import { onBeforeUnmount, onMounted } from 'vue'
import AppHeader from '@/components/AppHeader.vue'
import { useAuthStore } from '@/stores/auth'

const auth = useAuthStore()

function handleUnauthorized(): void {
  auth.clearSession()
}

onMounted(() => {
  window.addEventListener('imagenote:unauthorized', handleUnauthorized)
  void auth.restore()
})

onBeforeUnmount(() => {
  window.removeEventListener('imagenote:unauthorized', handleUnauthorized)
})
</script>

<template>
  <div class="app-shell">
    <AppHeader />
    <main class="app-main">
      <RouterView v-slot="{ Component, route }">
        <Transition name="page" mode="out-in">
          <component :is="Component" :key="route.fullPath" />
        </Transition>
      </RouterView>
    </main>
    <footer class="app-footer">
      <span>ImageNote</span>
      <span>把生活，写成图片笔记。</span>
    </footer>
  </div>
</template>
