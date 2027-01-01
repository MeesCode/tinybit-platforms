import type { CSSProperties } from 'react';
import type { FrameCyclesReading } from '../engine/useFrameCycles';

// Subsystem colors: the first five slots of the categorical palette, dark steps,
// in fixed order (validated against the footer background #1a1a22)
export const CYCLE_SEGMENTS = [
    { key: 'graphics', label: 'graphics', color: '#338ced' },
    { key: 'luaVm',    label: 'lua',      color: '#e76624' },
    { key: 'luaPool',  label: 'gc',       color: '#00a888' },
    { key: 'audio',    label: 'audio',    color: '#d28e05' },
    { key: 'other',    label: 'other',    color: '#e24d8b' },
] as const;

const BACKGROUND = '#1a1a22';
const BORDER     = '#2a2a35';
const TEXT       = '#c6c6cf';
const DIM        = '#6B6B76';
const TRACK      = '#2a2a35';
const OVER       = '#DC2626';   // status red, as in the heap meter
const BAR_WIDTH  = 140;

function formatCycles(n: number): string {
    if (n >= 1_000_000) return `${(n / 1_000_000).toFixed(1)}M`;
    if (n >= 1_000) return `${Math.round(n / 1_000)}k`;
    return `${n}`;
}

const rowStyle: CSSProperties = {
    display: 'flex',
    alignItems: 'center',
    gap: 10,
    height: 24,
    padding: '0 10px',
    background: BACKGROUND,
    borderTop: `1px solid ${BORDER}`,
    fontFamily: 'ui-monospace, SFMono-Regular, Menlo, monospace',
    fontSize: 11,
    color: TEXT,
    flexShrink: 0,
    whiteSpace: 'nowrap',
    overflow: 'hidden',
};

// the legend gives way first on a narrow pane, so the readout stays whole:
// items that don't fit wrap onto a hidden second line instead of being cut off
const legendStyle: CSSProperties = {
    display: 'flex', flexWrap: 'wrap', columnGap: 8, rowGap: 24, height: 14, lineHeight: '14px',
    color: TEXT, minWidth: 0, overflow: 'hidden',
};

export function CycleMeter({ reading }: { reading: FrameCyclesReading }) {
    const label = 'Cycles';

    if (reading.state !== 'live') {
        const text = reading.state === 'unavailable' ? 'unavailable' : 'idle';
        return (
            <div role="status" aria-live="off" style={{ ...rowStyle, color: DIM }}>
                <span>{label} — {text}</span>
                <div style={{ width: BAR_WIDTH, height: 6, background: TRACK, borderRadius: 3, flexShrink: 0 }} />
            </div>
        );
    }

    const c = reading.cycles;
    const over = c.total > c.budget;
    // over budget: the bar spans the total, and a marker shows where the budget ends
    const scale = Math.max(c.total, c.budget);
    const pct = Math.round((c.total / c.budget) * 100);
    const readout = `${formatCycles(c.total)} / ${formatCycles(c.budget)} (${pct}%)`;
    const parts = CYCLE_SEGMENTS.map((s) => ({ ...s, value: c[s.key] })).filter((s) => s.value > 0);
    const summary = parts.map((s) => `${s.label} ${formatCycles(s.value)}`).join(', ');

    return (
        <div role="status" aria-live="off" style={rowStyle}>
            <span>{label}</span>
            <div style={{ position: 'relative', flexShrink: 0 }}>
            <div
                data-testid="cycle-bar"
                aria-label={`${label} of the busiest recent frame: ${readout}${over ? ', over budget' : ''}. ${summary}`}
                style={{ width: BAR_WIDTH, height: 6, background: TRACK, borderRadius: 3, display: 'flex', gap: 2, overflow: 'hidden' }}
            >
                {parts.map((s) => (
                    <div
                        key={s.key}
                        data-testid={`cycle-${s.key}`}
                        title={`${s.label}: ${formatCycles(s.value)} cycles`}
                        style={{ flex: `${s.value} 1 0`, background: s.color }}
                    />
                ))}
                {!over && <div style={{ flex: `${c.budget - c.total} 1 0` }} />}
            </div>
            {over && (
                <div
                    data-testid="cycle-budget-marker"
                    title={`budget: ${formatCycles(c.budget)} cycles`}
                    style={{ position: 'absolute', left: `${(c.budget / scale) * 100}%`, top: -3, bottom: -3, width: 2, marginLeft: -1, background: TEXT }}
                />
            )}
            </div>
            <div style={legendStyle} aria-hidden>
                {CYCLE_SEGMENTS.map((s) => (
                    <span key={s.key} style={{ display: 'inline-flex', alignItems: 'center', gap: 3 }}>
                        <span style={{ width: 6, height: 6, borderRadius: 2, background: s.color }} />
                        {s.label}
                    </span>
                ))}
            </div>
            <span style={{ color: over ? OVER : TEXT, marginLeft: 'auto', flexShrink: 0 }}>
                {over ? `⚠ over budget ${readout}` : readout}
            </span>
        </div>
    );
}
