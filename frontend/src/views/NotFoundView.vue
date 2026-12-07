<template>
  <section class="not-found">
    <span class="eyebrow">404</span>
    <h1>这一页还没有被写下。</h1>
    <p>你访问的页面不存在，或者已经被移动。</p>
    <RouterLink class="button primary" :to="{ name: 'home' }">回到发现</RouterLink>
  </section>
</template>
