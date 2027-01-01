import { useEffect, useState } from 'react';
import type { Runtime } from './runtime';
import type { FrameLoopState } from './frameLoop';
import type { FrameCycles } from './tinybit';

export type FrameCyclesReading =
    | { state: 'idle' }
    | { state: 'unavailable' }
    | { state: 'live'; cycles: FrameCycles };

const SAMPLE_INTERVAL_MS = 250;

// Samples the engine's cycle estimates: each reading is the busiest frame of
// the last 250 ms, so a single heavy frame isn't lost between samples.
export function useFrameCycles(runtime: Runtime | null, engineState: FrameLoopState): FrameCyclesReading {
    const [reading, setReading] = useState<FrameCyclesReading>({ state: 'idle' });

    useEffect(() => {
        if (!runtime || engineState !== 'running') {
            setReading({ state: 'idle' });
            return;
        }
        const read = runtime.tb.frameCycles;
        if (typeof read !== 'function') {
            setReading({ state: 'unavailable' });
            return;
        }
        read();  // drop frames from before this run
        const id = setInterval(() => {
            const cycles = read();
            if (cycles.budget > 0) setReading({ state: 'live', cycles });  // no frame ran: keep the last reading
        }, SAMPLE_INTERVAL_MS);
        return () => clearInterval(id);
    }, [runtime, engineState]);

    return reading;
}
