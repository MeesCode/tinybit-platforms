import { forwardRef, useImperativeHandle, useRef, type CSSProperties } from 'react';
import type { Runtime } from '../engine/runtime';
import type { FrameLoopState } from '../engine/frameLoop';
import { MdVibration } from 'react-icons/md';
import { useLuaHeap } from '../engine/useLuaHeap';
import { useFrameCycles } from '../engine/useFrameCycles';
import { CycleMeter } from './CycleMeter';
import { useVibrating } from '../engine/useVibrating';
import { LUA_HEAP_CAPACITY } from '../engine/limits';
import { MeterFooter } from './MeterFooter';

export interface CanvasPaneProps {
    runtime: Runtime | null;
    engineState: FrameLoopState;
}

const wrapStyle: CSSProperties = {
    height: '100%',
    display: 'flex',
    flexDirection: 'column',
    minHeight: 0,
    background: '#F1F1F4',
};

const canvasAreaStyle: CSSProperties = {
    flex: 1,
    minHeight: 0,
    display: 'flex',
    alignItems: 'center',
    justifyContent: 'center',
    containerType: 'size',
    position: 'relative',
};

const vibrateBadgeStyle: CSSProperties = {
    position: 'absolute',
    top: 12,
    right: 12,
    display: 'flex',
    alignItems: 'center',
    gap: 4,
    padding: '3px 8px',
    borderRadius: 999,
    background: '#ED225D',
    color: '#fff',
    fontSize: 12,
    fontWeight: 600,
    pointerEvents: 'none',
};

const canvasStyle: CSSProperties = {
    width: 'min(calc(100cqw - 16px), calc(100cqh - 16px))',
    aspectRatio: '1 / 1',
    imageRendering: 'pixelated',
    background: '#000',
    border: '1px solid #ECECF0',
    borderRadius: 4,
};

export interface CanvasHandle { getCanvas(): HTMLCanvasElement | null; }

export const CanvasPane = forwardRef<CanvasHandle, CanvasPaneProps>(function CanvasPane(
    { runtime, engineState }, ref,
) {
    const canvasRef = useRef<HTMLCanvasElement | null>(null);
    useImperativeHandle(ref, () => ({ getCanvas: () => canvasRef.current }), []);

    const heap = useLuaHeap(runtime, engineState);
    const cycles = useFrameCycles(runtime, engineState);
    const vibrating = useVibrating(runtime, engineState === 'running');

    const used = heap.state === 'live' ? heap.used : null;
    const cap  = heap.state === 'live' ? heap.cap  : LUA_HEAP_CAPACITY;
    const idleText = heap.state === 'unavailable' ? 'unavailable' : 'idle';

    return (
        <div style={wrapStyle}>
            <div style={canvasAreaStyle}>
                <canvas
                    ref={canvasRef}
                    width={128}
                    height={128}
                    style={canvasStyle}
                    className={vibrating ? 'tb-vibrating' : undefined}
                    aria-label="TinyBit display"
                />
                {vibrating && (
                    <div style={vibrateBadgeStyle} role="status">
                        <MdVibration size={14} aria-hidden /> Vibrating
                    </div>
                )}
            </div>
            <MeterFooter
                label="Lua heap"
                used={used}
                cap={cap}
                mode="dark"
                idleText={idleText}
            />
            <CycleMeter reading={cycles} />
        </div>
    );
});
