import { describe, expect, it } from 'vitest';
import { render, screen } from '@testing-library/react';
import { CycleMeter } from './CycleMeter';

const cycles = (over: boolean) => ({
    graphics: 500_000, luaVm: 300_000, luaPool: 50_000, audio: 80_000, other: 1_200,
    total: over ? 2_931_200 : 931_200, budget: 2_500_000,
});

describe('CycleMeter', () => {
    it('shows idle before a game runs', () => {
        render(<CycleMeter reading={{ state: 'idle' }} />);
        expect(screen.getByText(/Cycles — idle/)).toBeTruthy();
    });

    it('draws one segment per subsystem and the total against the budget', () => {
        render(<CycleMeter reading={{ state: 'live', cycles: cycles(false) }} />);
        for (const k of ['graphics', 'luaVm', 'luaPool', 'audio', 'other']) {
            expect(screen.getByTestId(`cycle-${k}`)).toBeTruthy();
        }
        expect(screen.getByText('931k / 2.5M (37%)')).toBeTruthy();
        expect(screen.queryByTestId('cycle-budget-marker')).toBeNull();
    });

    it('marks the budget and says so in text when a frame goes over', () => {
        render(<CycleMeter reading={{ state: 'live', cycles: cycles(true) }} />);
        expect(screen.getByTestId('cycle-budget-marker')).toBeTruthy();
        expect(screen.getByText(/⚠ over budget 2.9M \/ 2.5M \(117%\)/)).toBeTruthy();
        expect(screen.getByTestId('cycle-bar').getAttribute('aria-label')).toMatch(/over budget/);
    });
});
