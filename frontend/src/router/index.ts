import { createRouter, createWebHistory } from 'vue-router'
import { getToken } from '@/api/token'
import HomeView from '@/views/HomeView.vue'
import LoginView from '@/views/LoginView.vue'
import RegisterView from '@/views/RegisterView.vue'
import NoteDetailView from '@/views/NoteDetailView.vue'
import ComposerView from '@/views/ComposerView.vue'
import ProfileView from '@/views/ProfileView.vue'
import RankingView from '@/views/RankingView.vue'
import NotFoundView from '@/views/NotFoundView.vue'

const router = createRouter({
  history: createWebHistory(),
  // HomeView and RankingView restore their feed scroll position after their
  // asynchronous data has loaded. Other routes always start at the top.
  scrollBehavior: () => ({ top: 0 }),
  routes: [
    { path: '/', name: 'home', component: HomeView },
    { path: '/rankings', name: 'rankings', component: RankingView },
    { path: '/login', name: 'login', component: LoginView, meta: { guestOnly: true } },
    { path: '/register', name: 'register', component: RegisterView, meta: { guestOnly: true } },
    { path: '/notes/new', name: 'compose', component: ComposerView, meta: { requiresAuth: true } },
    {
      path: '/notes/:id',
      name: 'note',
      component: NoteDetailView,
      props: true,
    },
    {
      path: '/notes/:id/edit',
      name: 'edit-note',
      component: ComposerView,
      meta: { requiresAuth: true },
      props: true,
    },
    { path: '/users/:id', name: 'profile', component: ProfileView, props: true },
    { path: '/:pathMatch(.*)*', name: 'not-found', component: NotFoundView },
  ],
})

router.beforeEach((to) => {
  const hasToken = Boolean(getToken())
  if (to.meta.requiresAuth && !hasToken) {
    return { name: 'login', query: { redirect: to.fullPath } }
  }
  if (to.meta.guestOnly && hasToken) {
    return { name: 'home' }
  }
  return true
})

export default router
