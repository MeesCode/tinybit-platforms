import { useEffect, useRef, useState } from 'react';
import type { Runtime } from './runtime';

// True while the running game's vibrate() is active. Polled once per animation
// frame; React only re-renders when the value flips. Also buzzes the device
// where the browser can (Android; iOS has no navigator.vibrate, desktops no motor).
export function useVibrating(runtime: Runtime | null, running: boolean): boolean {
    const [on, setOn] = useState(false);

    useEffect(() => {
        const vibrating = runtime?.tb.vibrating;
        if (!running || typeof vibrating !== 'function') {
            setOn(false);
            return;
        }
        let id = 0;
        const sample = () => {
            setOn(vibrating());
            id = requestAnimationFrame(sample);
        };
        sample();
        return () => { cancelAnimationFrame(id); setOn(false); };
    }, [runtime, running]);

    // The engine times the vibration: ask for a long buzz, cancel it on stop.
    const buzzing = useRef(false);
    useEffect(() => {
        if (typeof navigator.vibrate !== 'function' || on === buzzing.current) return;
        buzzing.current = on;
        navigator.vibrate(on ? 10_000 : 0);
    }, [on]);

    return on;
}
