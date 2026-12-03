# Feature: apps memory reserve trim

One-line patch to the apps runtime (`reserve-768k.patch`, against
upstream `esp32/components/muse_apps/muse_apps.c`).

## Why

The app runner grants an app a PSRAM budget of *free PSRAM minus a
reserve for the rest of the gadget*, and refuses to run anything when
that budget would be under 1 MB. Upstream's reserve is 1 MB. On this
board the firmware baseline leaves about 1,990 KB of PSRAM free, so
the budget came to ~970 KB and **no app could ever run** — `app.run`
answered "not enough memory: 1993 KB free, an app needs at least
1024 KB plus 1024 KB to spare" no matter what was running. (The
pocket watch canvas was the first suspect; it frees on dismiss and
was not the holder. The baseline itself is.)

## The change

`RESERVE_BYTES`: 1024 KB → 768 KB. The 1 MB minimum budget is
untouched, so an app still gets a full megabyte before it may run;
GYRE uses about 550 KB of it (its 466×466 canvas is 424 KB). After
the patch the budget computes to ~1,225 KB, and with GYRE running
about 675 KB of PSRAM still stands free for the rest of the gadget —
far beyond the voice pipeline's documented needs (its Noise send
reserve is 16 KB). Shipped in the Arcade edition 2026.12.3.2.
