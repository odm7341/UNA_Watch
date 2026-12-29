# Workout Sense 0.1.0

Experimental auto-start utility for UNA Watch 1.7.0. Copy
`WorkoutSense_0.1.0.uapp` to `Apps/WorkoutSense/` and reboot. Keep your
current watchface. The watch needs correct date/time and free storage.

## Use

1. Move steadily. After five consecutive rhythmic windows (about 80 seconds
   of sampled movement) the service requests a brief vibration and opens
   its picker. This is a best-effort GUI request; open Workout Sense from
   Utilities if needed. A candidate expires after about 80 seconds of
   non-rhythmic motion or 10 minutes from the estimated start.
2. L1/L2 scroll the choices. The middle row is selected. If it says
   **Choose type**, scroll first. Options: indoor row, outdoor row, walk,
   run, cycle, hike, other. R1 accepts, keeping the elapsed time shown.
   R2 dismisses the candidate and suppresses suggestions for five minutes.
3. While recording, R2 hides the screen. Reopen the utility and press R1
   twice to finish and save. R2 cancels the finish confirmation. If saving
   fails, check storage and retry with R1. There's no automatic finish.
4. If no prompt appears, open Workout Sense and select a **manual start**
   before a session. This starts from now. For a useful initial example,
   record at least two minutes of steady movement and save. Try both
   indoor and outdoor rowing on separate outings. Use the same wrist.

## What is recorded

Data stays in the app folder. `Activity/activity_<UTC>.fit` contains a
timed session, lap and timer events. Automatic timing starts at the first
qualifying window, which can be later than the physical start. There is
no GPS, heart rate, distance, power or stroke count in this build. Motion
is stored separately in `motion_<UTC>_<label>.bin`: six unsigned bytes per
window (rhythm/minute, correlation percent, RMS acceleration ×20, X and Y
energy percentages, and first-difference energy ratio ×50). At most four
hours of motion are retained. Sessions live in RAM until save; unexpected
power loss can lose a session. The app tries to save on normal service stop.

## Learning and limitations

Motion or hardware walk/run events trigger a batched 12.5 Hz accelerometer
request. The detector checks repeating motion in 200-sample windows and
backs off for a minute after two misses. Each saved workout with at least
three rhythmic windows teaches one representative pattern from the first
15 qualifying windows. The four newest examples per label are retained
in `learn.bin`. Only close, distinct matches preselect a label; hardware
walk/run classification is a fallback. A dismissal doesn't teach a label.
The model learns the suggested **type**, not the trigger thresholds.
Similar indoor and outdoor movements may always require a choice.

This build has synthetic host tests, not watch validation. Try a short
manual recording, then repeat hands-free. Note missed starts, false prompts,
timing error and battery use with and without the app. It doesn't check
whether another workout app is already recording. Avoid simultaneous timers.

## Reproduce

Use the SDK pinned by kernel v1.7.0 (`f7de9da0151d29b7953c958a17140fc7c60ab913`),
STM32CubeCLT 1.22.0 ARM tools on PATH, and SDK packer dependencies.
From the repository root with `UNA_SDK` exported:

```sh
sh WorkoutSense/test.sh
cmake -S WorkoutSense/Software/Apps/WorkoutSense-CMake -B WorkoutSense/build -DBUILD_VERSION=0.1.0
cmake --build WorkoutSense/build -j4
```
