# UNA Watch battery profiler — handoff

## Resume here

The user wants to find **which app or process is draining their watch and how much**. They reported “Ok its logging.” No CSVs have been supplied, no culprit has been identified, and they haven't confirmed the exact firmware string or which files appeared. **Start with the logs, not another firmware install.**

Ask for matching `profile_*.csv` and `battery_*.csv` from `/Log/Battery/`. A few minutes is enough to check capture; for diagnosis the user was asked to collect 6–12 hours of normal unplugged use, ideally overnight. Ask about workout/GPS, charging, reboot and sleep times. They use a phone and Bluetooth for file transfers; run the analysis for them. Keep raw logs private (device identifiers in filenames, app and task names in data).

If only `battery_*.csv` exists, check **Settings → Device → Software**. Stock `1.7.0` can log battery telemetry. The custom build `1.7.0-prof1` also produces task profiles. Battery logs alone cannot identify processes.

## Published build

- [Fork and branch](https://github.com/odm7341/una-kernel-public/tree/power-profiler-v1.7.0) — `power-profiler-v1.7.0`, based on upstream `v1.7.0` (`114fe126`). Published commit `fe7d6af04643294e04c4f7ac64782378fae95dd9`.
- [Experimental release](https://github.com/odm7341/una-kernel-public/releases/tag/profiler-1.7.0-prof1) includes `UnaWatch-Kernel_1.7.0-prof1.ota`, `power_report.py` and [POWER.md](https://github.com/odm7341/una-kernel-public/blob/fe7d6af/POWER.md).
- OTA SHA-256: `dde99e554234840c6cf65b68bd0abd3fade895c509bc92d2b80c4c550dc92742`.
- [Final CI run](https://github.com/odm7341/una-kernel-public/actions/runs/48993095934) passed project links, firmware build and host tests. Local CTest passed `task-power`, `power-report` and `una-host-tests`. No independent hardware validation, calibration or profiler overhead measurement yet.
- Full build checkout: `/tmp/opencode/kernel` (temporary; `origin` is upstream, `fork` is the user's repo). `/mnt/repos/una-kernel-public` is a separate sparse checkout. The watch app repo's `BatteryTracker` glance does not do attribution. No Android OTA installer was implemented.

If the temporary checkout is gone, download the release's Python script for analysis. For firmware work, clone the fork with `--branch power-profiler-v1.7.0 --recurse-submodules`.

## Analyze one recording

Python 3.9+, standard library. From the kernel checkout, substitute actual paths:

```sh
python3 power_report.py profile_0001.csv profile_0002.csv
python3 power_report.py --processes profile_0001.csv profile_0002.csv
python3 power_report.py --compare APPID_HEX off.csv on.csv
```

1. Supply rollover segments from **one session** in chronological order. Separate reboots and logger restarts. The script takes profile files only. Check sequence continuity, `Tasks` vs rows, `Dropped`, nonzero cycles and plausible `UptimeMs`. The first snapshot is a baseline. Check app IDs against `Apps/app_list.json` if available; task names truncate at 15 characters.
2. Report accepted duration, total watch discharge in mAh, mAh/hour, excluded intervals and most active apps/tasks. The script aggregates across the session. To investigate spikes, separately align `battery_*.csv` with profile windows using `Seq` and `UptimeMs` within the same session. Count `QH` **once per snapshot**, not once per task. Review USB, charging, resets, current, `RepSOC` and overnight vs daytime patterns. QH resolution is 0.5 mAh; use longer windows rather than assigning a single step to a minute.
3. `G` and `S` are GUI and service tasks grouped by app ID; `K` means kernel or unmapped. Dispatches are scheduler selections, **not physical wakeups**. CPU cycle share is **not battery percentage**. Interrupts, shared workers, idle, display, Bluetooth and sensor costs complicate attribution. A low-CPU app can keep GPS active. Check the profiler's own work, too.
4. For a suspect, compare matched runs with the app absent vs active. Keep settings, activity and duration similar; repeat in reverse order. `--compare` reports the duration-adjusted difference in whole-watch consumption, not direct app metering. Leave `--mah-per-gcycle` unset unless independently calibrated; it estimates only CPU cost. Avoid presenting correlation as a diagnosis.

## Capture and recovery

The firmware reads `/debug_settings.json` at boot. Its absence is normal. If needed, create it with the JSON below, or merge `battCfg` into existing settings without replacing other fields. Reboot after transferring. Restore prior settings or set `logEnable` false and reboot after testing.

```json
{"version":1,"battCfg":{"logEnable":true,"period":60}}
```

Copy logs before rotation (ten roughly 1 MiB segments per prefix). Copying an OTA over Bluetooth alone does not install it: the phone must also issue the firmware-update command for `/Update/*.ota`. USB bootloader installation uses the OTA at the bootloader drive root. Preserve the factory `.gld`; use the official 1.7.0 OTA for rollback. Do not modify the watch or publish logs without explicit authorization.

## Implementation pointers

In the kernel fork, `Software/App/UnaWatch-CubeIDE/Core/Inc/TaskPower.hpp` holds double-buffered counters. `FreeRTOSConfig.h` and `Core/Src/main.cpp` hook context switches; `Software/Libs/Source/Components/App/{Application,Loader}.cpp` map static task handles to app IDs. `Software/Libs/Source/Components/Loggers/BatteryLogger.cpp` rotates task windows alongside MAX17262 telemetry. Limits: 32 simultaneous app task mappings, 64 tasks per window, 32-bit DWT deltas per dispatch. Tests live in `Tests/Host/TaskPowerTest.cpp` and `Tests/Host/test_power_report.py`.
