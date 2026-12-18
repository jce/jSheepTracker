# jSheepTracker

Track a sheep's activity to get an early lambing warning on your phone.

jSheepTracker is a sheep-mounted sensor node (ESP32-C6 + 9-DoF IMU) that monitors
the behaviour of a sheep and raises an alarm before lambing starts, so you
don't have to watch the paddock day and night.

<img src="doc/IMG_20261218_120148_592.jpg" alt="Eira carrying the prototype sensor box." height="400">

## How it should work

* A **node** on the sheep's collar measures heading (e-compass), rotation
  (gyroscope) and vibration energy to classify behavior: grazing,
  ruminating, restlessness, running.
* The node drains the IMU's hardware FIFO once per second, averages the
  samples and sends 15-minute batches to a **home station** over WiFi,
  which covers the paddock.
* Rising restlessness at unusual hours is the early lambing signature;
  the home station sends an **SMS alert** to your phone.

## Hardware (V1)

* ESP32-C6-DevKitC-1-N8 (8 MB flash)
* Adafruit 4517: LSM6DSOX (accel/gyro) + LIS3MDL (magnetometer)
* 2x 18650 cells (2P), IP65 enclosure on a collar

## What works

* Full 9-axis readout: accel/gyro from the LSM6DSOX FIFO (incl. temperature),
  LIS3MDL magnetometer.
* 1 Hz sample raster, sleep-safe timestamps.
* Batched WiFi uploads to the home station: peek-then-pop ring buffer,
  data survives failed POSTs
* NTP time sync in a bounded WiFi window
* Low-battery shutdown at 3.05 V cutoff (brownout is the airbag, not the policy)
* OTA firmware update.
* Battery & energy management (sleep/measure/send cycles)
  
## Roadmap

* Behaviour classification & adaptive thresholds for lambing detection
* Drift-free timing for sampling.
* Magnetometer calibration (hard/soft iron) in the final enclosure
* WiFi coverage of the paddock (RSSI measurement)
* SMS gateway for phone alerts
* V1.1+: NOMINAL mode, low-power sensing, calibration in NVS
* HTTPS home station
* Signed firmware?

## Repository layout
```
tracker/    node firmware (ESP-IDF, C)
home/       home station daemon (Python, stdlib http.server)
doc/        datasheets, protocol notes, photos
```

## Status

First complete chain: validated sensors on the bench, first live check-in,
and the first prototype on the sheep.

<img src="doc/Screenshot at 2026-12-18 14-35-59.png" alt="Eira's first real data: 9-axis plot over two hours." height="400">


  
