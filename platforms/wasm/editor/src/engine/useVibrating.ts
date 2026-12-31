import { useEffect, useState } from 'react';
import type { Runtime } from './runtime';

// True while the running game's vibrate() is active. Polled once per animation
// frame; React only re-renders when the value flips. Also buzzes the device
// where the browser can (Android; iOS has no navigator.vibrate, desktops no motor).
export function useVibrating(runtime: Runtime | null, running: boolean): boolean {
    const [on, setOn] = useState(false);

    useEffect(() => {
        const vibrationMs = runtime?.tb.vibrationMs;
        if (!running || typeof vibrationMs !== 'function') {
            setOn(false);
            return;
        }
        const canBuzz = typeof navigator.vibrate === 'function';
        let last = 0;
        let lastTime = performance.now();
        let id = 0;
        const sample = () => {
            const now = performance.now();
            const left = vibrationMs();
            // The time left only jumps when the game calls vibrate() or stops it
            // early. Then buzz for exactly what is left (0 cancels), so the phone
            // stops on its own instead of relying on a later cancel.
            const expected = Math.max(0, last - (now - lastTime));
            if (canBuzz && Math.abs(left - expected) > 10) navigator.vibrate(left);
            last = left;
            lastTime = now;
            setOn(left > 0);
            id = requestAnimationFrame(sample);
        };
        sample();
        return () => {
            cancelAnimationFrame(id);
            if (canBuzz && last > 0) navigator.vibrate(0);
            setOn(false);
        };
    }, [runtime, running]);

    return on;
}
