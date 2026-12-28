/// The device's clock of `performanceNow()`, in milliseconds. It counts the time asleep, which
/// `std::time::Instant` leaves out.
pub fn running_ms() -> f64 {
    #[cfg(target_vendor = "apple")]
    {
        extern "C" {
            fn clock_gettime_nsec_np(clock: i32) -> u64;
        }
        const CLOCK_MONOTONIC_RAW: i32 = 4;
        // SAFETY: the call only reads the kernel's clock.
        unsafe { clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) as f64 / 1e6 }
    }
    #[cfg(not(target_vendor = "apple"))]
    std::time::UNIX_EPOCH
        .elapsed()
        .map_or(0., |time| time.as_secs_f64() * 1_000.)
}
