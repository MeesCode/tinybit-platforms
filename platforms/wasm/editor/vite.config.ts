import { fileURLToPath } from 'node:url';
import { defineConfig, searchForWorkspaceRoot } from 'vite';
import react from '@vitejs/plugin-react';

// Shared cartridges at the repo root (games/), used by every platform.
const gamesDir = fileURLToPath(new URL('../../../games', import.meta.url));

export default defineConfig({
    plugins: [react()],
    base: './',
    resolve: { alias: { '@games': gamesDir } },
    server: {
        port: 5173,
        // games/ is outside the editor folder; let the dev server read it.
        fs: { allow: [searchForWorkspaceRoot(process.cwd()), gamesDir] },
    },
    preview: { port: 4173, allowedHosts: ['tinybit.mees.space'] },
});
