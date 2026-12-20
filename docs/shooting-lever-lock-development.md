# Shooting Lever Lock — experimental development record

**Not installable.** Initial phase: this branch was an offline proof of concept, not a firmware
release. The proposed lock is not selectable in camera builds and the experimental
mapping migrates to Stock outside host testing. No device testing has occurred.

## Target and scope

- Sony ZV-E10 first generation, firmware 2.02 (target; compatibility not verified).
- Suppress both W/T directions in still, movie and S&Q shooting, including the
  unwanted warning with a non-power-zoom lens. Preserve native playback magnification.
- Preserve native menu routing. Unknown/unverified contexts pass through.
- Existing Stock and global Disable mappings remain unchanged; the latter
  still disables playback zoom. No native custom key slots are allocated.

## Offline verification

```sh
gcc -std=c11 -Wall -Wextra -Werror -DZVP_HOST_TEST=1 -Iinclude \
  tests/test_zvp_shoot_lock.c src/zvp_input_hook.c -o /tmp/test_zvp_shoot_lock
/tmp/test_zvp_shoot_lock
```

54 packet-routing checks, slot assertions, existing mode dial and driver unit tests,
zoom-disabled input compilation, and a non-host mapping fallback check passed on a
desktop GCC build. CMake test registration is included but not run. Context is
injected, not read from a camera. Full upstream host suite and ARM build not run.

## Before any camera release

1. Resolve a reliable, fresh native context (still/movie/S&Q, playback and
   native UI). Ensure unknown fails open, and avoid slow native calls on input thread.
2. Audit the direct createEvent interception in src/zvp_entry.c. Prevent bypasses;
   keep press/release routing consistent across context transitions, mapping
   changes and reset. Validate actual primary/auxiliary event ordering.
3. Only after integration, expose the menu option (stock default), update
   translations/glyphs, and confirm rollback/reset behaviour.
4. Verify the pinned submodules, full host suite, ARMv7 soft-float EABI5 build and
   upstream ELF ABI checks. Prepare a minimal English custom profile, excluding
   unrelated RAW14/AWB and video modifications. LCD controls are a separate task.
5. Follow upstream supervised backup, recovery and deployment procedures. Verify
   shutter, AF, still RAW/JPEG, movie/S&Q recording, playback zoom, stock menus,
   reboot and lock-off restoration. Do not change stock firmware.

No release artifact is supplied by this commit.

## Phase 3A — read-only shadow diagnostics (firmware 2.02 gate)

The source now includes a diagnostic integration, not active lever suppression.
On the exact CUSTOM/ZOOM_LEVER-only CMake profile it periodically observes the
native context on the UI thread, and records raw W/T packets plus direct
createEvent calls via a bounded nonblocking queue. No new input-thread native
getter, no new UI entry, no lock activation. All other CUSTOM profiles retain
upstream behavior. This exact diagnostic profile explicitly disables RAW14,
AWB and capture probes in addition to all optional non-zoom modules.

The upstream category reader uses validated **2.03** exposure model offsets.
On **2.02**, category may remain unknown. Do not bypass that signature guard.
The observer distinguishes unresolved flags from false, accepts positive
playback/native UI even when other flags are missing, and does not infer shooting
from the absence of playback. Snapshot age over 250 ms is logged as unknown.
State logs: `known` and `active` masks (PB=01, PB-open=02, MENU=04, Fn=08,
QNavi=10, caution=20, movie=40, recording=80); categories/contexts:
0 unknown, 1 still, 2 movie, 3 S&Q, 4 playback, 5 native UI. Event sources:
1 slide, 2 servant, 3 callback, 4 createEvent. For sources 1–3, value is raw
w2; for 4 it is the native createEvent flag. Logs are capped; dropped counter
indicates missed observations. These samples are diagnostic, not a validated
real-time eligibility signal. The stock plugin itself still uses its existing
preload and boot mechanisms.

### Build gate

Use the fork's **Custom Plugin Build** on this development branch, CUSTOM, English,
all feature boxes OFF except feat_zoom_lever ON. On the exact profile, check
the configure log includes `SHOOT_LOCK_DIAGNOSTICS=ON; RAW14=OFF; AWB=OFF; CAPTURE_PROBE=OFF`.
Verify the host suite, compiler output, SHA256 manifest and ELF ABI before any
installation. No new camera-visible string is added; experimental label is
host-only and the non-host metadata falls back to the existing Stock labels.
If the branch needs a font regeneration before ARM compilation, follow the
upstream font tool instructions. Keep main untouched.

### On-camera prerequisites (not authorization to install)

First perform the upstream supervised model/firmware, SD card, connection and
read-only baseline checks. Confirm an independent backup/recovery route and no
existing mods before staging an ABI-verified artifact. Do not use the global
Disable setting. With stock W/T behavior, move through still RAW, JPEG, movie
standby, recording, S&Q, playback (including magnification), MENU and Fn;
allow a second per transition then make discrete W and T presses. Collect
`[shootdiag]` lines and relevant `[rocker]` lines. Do not expose device IDs,
personal media, or private logs in the public fork. Warning suppression is
intentionally absent from this observation build.

Host checks: 54 simulated lever packet assertions plus 24 observer assertions.
The 2.02 device, ARM cross-build, and complete runtime integration remain pending.

## Phase 3B — active runtime candidate (unvalidated on camera)

The 2.02 camera observations confirmed all eight status flags, all three
shooting categories and native playback/menu/Fn/caution states. Recording
from still mode had category STILL with both native movie and recording
flags set; this combination now classifies as movie. A lone inconsistent
movie/recording flag is still unknown.

The exact CUSTOM / ZOOM_LEVER-only build now enables
`SHOOT_LOCK_ACTIVE=ON` in addition to diagnostics. It intercepts only the
observed W/T `InputService::createEvent` IDs (base 0x15010200 / 0x15010210,
suffixes 1/2/4 and 5/6/8, flag 4). The raw callback remains stock; no broad
thread suppression is added. The existing experimental mapping remains
host-only. The active test is automatic when both lever mappings are Stock;
normal upstream remappings are not changed. No warning/config library is
patched by this feature.

New gestures require two consecutive matching UI observations, a snapshot
no older than 200 ms, no other recent panel/touch transition event (400 ms),
no native playback/menu fast veto, and a normal plugin-active state.
Unknown, stale or conflicting contexts fail open. Each direction latches
the decision through both observed streams' release edges, including
repeats and changes of context. Direct event logs include `blocked=0/1`.
Timing guard is conservative; rapid transitions can still allow a warning.
The host tests cover the observed native route, unrelated keys, stale and
invalid states, independent directions and wraparound; ARM build and
real hardware interception effectiveness are not yet confirmed. Do not
deploy before CI/ABI checks and supervised replacement/rollback review.
Keep the old diagnostic binary and recovery backups. No new UI strings.

## Phase 3C — timing refinement after initial hardware test

The active candidate was successfully mapped on firmware 2.02, and the user
reported that most warnings disappeared. In a capped log, 136 of 144 direct
still-context events were intercepted; all 90 direct playback-context events
passed. Two missed initial presses occurred with observed state ages of 206
and 201 ms, then caution flags appeared. This is consistent with the original
200 ms expiry rather than a new long-hold event type.

The UI-thread polling interval is reduced from 120 to 60 ms and the bounded
packed-snapshot age limit increased from 200 to 250 ms. The two matching reads,
400 ms panel/touch transition holdoff, positive playback/menu fast vetoes,
and gesture ownership rules remain unchanged. No expired/unknown context is
promoted to shooting. These are a conservative timing adjustment, not a proof
of complete hardware reliability. Logs reserve 256 direct press/release
records separately from 512 raw/other records so repeat traffic cannot exhaust
the edge budget. Host regression tests reproduce both observed timestamp ages
and verify stale, playback and transition vetoes. Rebuild and verify on camera.
