import { fileURLToPath } from 'node:url';
import { defineConfig } from 'vitest/config';
import react from '@vitejs/plugin-react';

export default defineConfig({
    plugins: [react()],
    resolve: { alias: { '@games': fileURLToPath(new URL('../../../games', import.meta.url)) } },
    test: {
        globals: true,
        environment: 'jsdom',
        setupFiles: ['./test-setup.ts'],
        include: ['src/**/*.{test,spec}.{ts,tsx}'],
    },
});
