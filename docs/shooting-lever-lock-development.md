# Shooting Lever Lock — experimental host prototype

**Not installable.** This branch is an offline proof of concept, not a firmware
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
