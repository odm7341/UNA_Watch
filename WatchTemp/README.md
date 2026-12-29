# Watch Temp

Shows the UNA Watch's `AMBIENT_TEMPERATURE` sensor in °C and the difference
from the first valid reading since opening the glance. The stock firmware
sources this reading from the barometer. Wrist warmth can influence it, but
so can room temperature, airflow, and heating from the watch itself. This is
not a skin temperature measurement or a reliable estimate of its variation.

The glance requests readings only while open and stores nothing. It does not
sync to Android or Health Connect.

Copy `WatchTemp_0.1.0.uapp` to `Apps/WatchTemp/` on the watch's USB drive.
Safely eject, disconnect USB, reboot, and open **Watch Temp** in the glance
carousel. For a quick comparison, open it with the watch already at room
temperature, put it on without leaving the glance, and observe the change.
Reopening resets the comparison; it does not preserve a long-term baseline.

## Build

Use the STM32CubeCLT toolchain and the same pinned SDK and packer dependencies
as [SpO2 Check](../Spo2Check/README.md). From the repository root:

```sh
export UNA_SDK=/path/to/una-sdk
python3 Tools/watch-apps.py build WatchTemp \
  --sdk-revision b9869927e8688db001ec544dffde9c729ffa06c1 --version 0.1.0
```

The package is written to `WatchTemp/Software/Apps/WatchTemp-CMake/build/pinned/`.
