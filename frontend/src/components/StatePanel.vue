<script setup lang="ts">
defineProps<{
  loading?: boolean
  error?: string
  empty?: boolean
  emptyTitle?: string
  emptyText?: string
}>()

defineEmits<{ retry: [] }>()
</script>

<template>
  <div v-if="loading" class="state-panel" role="status" aria-live="polite">
    <span class="spinner" aria-hidden="true"></span>
    <p>正在加载…</p>
  </div>
  <div v-else-if="error" class="state-panel state-error" role="alert">
    <span class="state-icon">!</span>
    <h3>出了点问题</h3>
    <p>{{ error }}</p>
    <button class="button ghost small" type="button" @click="$emit('retry')">重试</button>
  </div>
  <div v-else-if="empty" class="state-panel">
    <span class="state-icon">✦</span>
    <h3>{{ emptyTitle || '这里还是空的' }}</h3>
    <p>{{ emptyText || '换个条件试试，或者开始写第一篇笔记。' }}</p>
    <slot />
  </div>
  <slot v-else />
</template>
