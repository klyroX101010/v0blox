import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

// Dev server: http://localhost:3000
// /api requests are proxied to the C++ backend on 127.0.0.1:8080.
// The Origin header is rewritten to an allowed dev origin so the backend's
// CSRF origin check accepts state-changing requests during development.
// Extra hostnames allowed to reach the dev server (comma separated, from the
// process environment). Needed for cloud preview hostnames; keep it out of git.
const extraHosts = (process.env.V0_DEV_ALLOWED_HOSTS ?? '')
  .split(',')
  .map((host) => host.trim())
  .filter(Boolean);

export default defineConfig({
  plugins: [react()],
  server: {
    host: '0.0.0.0',
    port: 3000,
    strictPort: true,
    allowedHosts: extraHosts,
    proxy: {
      '/api': {
        target: 'http://127.0.0.1:8080',
        changeOrigin: true,
        headers: { Origin: 'http://localhost:3000' },
      },
    },
  },
  build: {
    outDir: 'dist',
    sourcemap: false,
  },
});
