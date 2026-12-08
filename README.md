# jSheepTracker

Track a sheep's activity to get an early lambing warning on your phone.

jSheepTracker is a sheep-mounted sensor node (ESP32-C6 + 9-DoF IMU) that monitors the behaviour of a sheep and raises an alarm before lambing starts, so you don't have to watch the paddock day and night.

## How it works

- A **node** on the sheep's back measures heading (e-compass), rotation (gyroscope) and vibration energy to classify behaviour: grazing, ruminating, restlessness, running.
- The node sends batches to a **home station** over WiFi, which covers the paddock.
- Rising restlessness at unusual hours is the early lambing signature; the home station sends an **SMS alert** to your phone.

## Hardware (V1)

- ESP32-C6-DevKitC-1-N8 (8 MB flash)
- Adafruit 4517: LSM6DSOX (accel/gyro) + LIS3MDL (magnetometer)
- 2x 18650 cells (2P), IP65 enclosure on a harness

## Roadmap

- [ ] V1: raw data capture (CAPTURE mode) → home station → matplotlib analysis
- [ ] WiFi coverage of the paddock (RSSI mapping)
- [ ] Behaviour classification & adaptive thresholds for lambing detection
- [ ] SMS gateway for phone alerts
- [ ] Battery & energy management (sleep/measure/send cycles)
- [ ] Remote firmware updates (OTA over HTTPS)
- [ ] V1.1+: NOMINAL mode, low-power sensing, calibration in NVS

## Repository layout

```
tracker/    node firmware (ESP-IDF, C)
home/       home station daemon (Python, stdlib http.server)
doc/        various datasheets
```

## Status

Pile of proto boards on my desk.
