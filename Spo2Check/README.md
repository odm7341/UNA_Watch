# SpO2 Check

A standalone UNA Watch glance that checks whether the installed firmware
exposes a usable `SPO2` stream through the public SDK. It doesn't change the
firmware, SleepVue, or the Android app. It doesn't save or sync readings.

## Install and test

Copy `Spo2Check_0.1.0.uapp` to `Apps/Spo2Check/` on the watch's USB drive.
Safely eject, disconnect USB, and reboot. While wearing the watch and sitting
still, open **SpO2 Check** in the glance carousel and leave it visible for
30 seconds. Leave the glance to stop early, or open it again to run another check.

| Status | Meaning |
| --- | --- |
| No SpO2 sensor | The firmware didn't expose a default SpO2 sensor to the app. This doesn't rule out optical hardware support. |
| Sensor lookup error / Sensor connect failed | The lookup didn't complete, or a sensor was found but the stream couldn't start. |
| No samples received | The connection was acknowledged, but no samples arrived in the 30-second window. |
| No valid readings | Samples arrived, but none matched the SDK format and sanity checks. |
| Check complete | The glance received at least one well-formed sample. It shows the last such sample, the firmware's raw trust value, and the valid/total sample count. |

“Valid” here only means the expected two fields, a finite saturation above
0% and at most 100%, and a finite trust value. This is not a signal-quality
threshold or a medical accuracy check. For troubleshooting, share the status,
sample counts, and watch firmware version; no personal readings are needed.

## Build

Use the STM32CubeCLT toolchain, the UNA SDK at
`b9869927e8688db001ec544dffde9c729ffa06c1`, and Python with the SDK's packer
dependencies installed. From the repository root:

```sh
export UNA_SDK=/path/to/una-sdk
python3 Tools/watch-apps.py build Spo2Check \
  --sdk-revision b9869927e8688db001ec544dffde9c729ffa06c1 --version 0.1.0
```

The package is written to `Spo2Check/Software/Apps/Spo2Check-CMake/build/pinned/`.
