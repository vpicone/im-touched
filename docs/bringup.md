# Bring-up order

Mirror of spec §7. Do not skip.

1. **One screen, one camera.** Full pipeline including sync. Measure decode
   time and SPI transfer time on your specific board. Confirm 80 MHz SPI
   stable, else drop to 40.
2. **Two screens, two cameras.** Broadcast sync, verify phase-locked swap.
   Validate calibration mode (see [calibration.md](calibration.md)).
3. **Four screens in a small ring** (not yet spherical). Validates
   atlas -> slice -> send pipeline. Add heartbeat.
4. **First spherical rig, 6 screens** using octahedron vertices
   (+-X, +-Y, +-Z). Validates camera math, up-vector convention, pole
   handling, and the physical calibration procedure before committing to
   final N.
5. **Full N.** Single AP for N <= 12, dual AP for N >= 16. Adaptive
   quality driven by heartbeat completion rate.

## Per-step checkpoints

- [ ] Step 1: SPI stable at target rate; decode time measured.
- [ ] Step 1: `esp_psram_get_size()` > 0 at boot with OCT mode.
- [ ] Step 2: sync swap is phase-locked (no tearing visible across two screens).
- [ ] Step 2: calibration mode shows correct ID / hue / up-arrow.
- [ ] Step 3: heartbeat table in TD shows all four devices reporting.
- [ ] Step 4: perspective is correct from all 6 octahedron positions;
      no object "slide" when walking past.
- [ ] Step 5: all N devices above -75 dBm; see §6.3.
