# Wi-Fi vs. camera: investigation log

December 2026, while adding the OV2640 camera (`/api/camera.jpg`).

## Summary

| | Finding |
|---|---|
| **Symptom** | Once the camera was enabled, the car's Wi-Fi became unreliable: 20–100 % ping loss, requests taking 3–15 s, snapshots timing out; coloured horizontal lines in the frames. |
| **Cause 1** | **Full Wi-Fi transmit power.** At the ESP32's default (~20 dBm), any sustained transfer collapses after ~30 s, *with or without the camera*. Lower TX power → proportionally better. |
| **Cause 2** | **Camera clock (XCLK) ≥ 10 MHz** breaks Wi-Fi even with the TX power capped. |
| **Fix** | TX power capped at **8 dBm** (`BOARD_WIFI_MAX_TX_POWER_DBM`), XCLK at **8 MHz** (~10 fps at VGA). |
| **Result** | 5-minute snapshot soak: ~135 KB/s, 0 % ping loss, no failed requests. The coloured lines became rarer but still appear in darker scenes (see Image lines). |
| **Open** | The physical mechanism (most likely supply noise or RF coupling on the board) is not proven; it would need an oscilloscope or spectrum analyser. |

## Setup

- Car on battery (~8.0 V, 2× 18650) unless noted; ESP32-WROVER, OV2640 on the 24-pin connector.
- Router on channel 11, 20 MHz, 802.11b/g/n. The car sees it at RSSI −46 … −53 dBm (strong).
- Test client: a Mac on **wired** Ethernet to the same router, so the client's own Wi-Fi is not
  part of the path.
- Control: the router itself was pinged in parallel in several tests; it never lost a packet,
  so the problem is always on the car's radio link.

## Method

Two kinds of tests were used. The first kind turned out to be misleading.

1. **Short tests** (20–40 pings, a handful of requests). Useful to spot gross failure, but they
   only look at the first ~30 s after boot, and every configuration looked fine in that window.
2. **Soak test** (introduced later): from a fresh boot, fetch a URL back-to-back for **5 minutes**
   while pinging the car 4×/s, and report each 30-second window: successful/failed requests,
   throughput, ping loss, average RTT. Every result in the "Soak tests" table below uses it.

Temporary instrumentation (all removed afterwards):

- FreeRTOS run-time statistics (CPU share per task).
- A heartbeat task logging internal RAM, DMA RAM, PSRAM and RSSI every 5 s.
- A frame-rate measurement from the camera driver's frame timestamps.
- Changing one setting at a time and re-flashing for each run.

## Timeline

### Phase 1: camera on, short tests

| Experiment | Result | Conclusion at the time |
|---|---|---|
| Camera at XCLK 20 MHz, USB power only (battery off) | 73 % ping loss | Something is wrong |
| XCLK 10 MHz (still USB power) | 87 % loss | Not the clock frequency (wrong, see later) |
| Camera "idle" (`GRAB_WHEN_EMPTY`, USB power) | 100 % loss | Not the capture load |
| **Camera not started at all** (USB power) | **0 % loss, 37 ms requests** | The camera causes it |
| Battery switched on | 20 % loss | Power helps, but isn't all of it |
| Camera driver task moved to core 1 | 35 % loss | Not task placement |
| CPU statistics | Both cores ~92 % idle, `cam_task` 8 % | Not CPU load |
| Camera moved away from the antenna | 45 % loss | Not proximity |
| Camera interrupt moved to core 1 | 15 % loss | Not interrupt latency |
| Wi-Fi power save off | 50 % loss | Not power save |
| **XCLK stopped mid-run** (same boot) | 30 % → **0 %** loss | A running sensor disturbs Wi-Fi |
| Sensor output drive 3× → 1× | still lossy | Not signal edge strength |
| OV2640 standby mode | sensor stopped answering until a power cycle | PWDN/RESET aren't wired: avoid standby |
| XCLK sweep 5 → 8 MHz (light traffic) | 0 % loss, 7–10 fps | |
| XCLK sweep 10 → 20 MHz (light traffic) | 12–44 % loss, 15–27 fps | Settled on 8 MHz |

### Phase 2: camera mounted, it came back

After the camera was mounted on the head, light traffic was still fine, but **sustained load**
(50 snapshots, then 60 page loads) collapsed the link, and it stayed bad for minutes.

| Observation | Result |
|---|---|
| Router pinged in parallel | 0 % loss, so the problem is the car's link, not the network |
| Lens covered (black frames, 8.9 KB) | Recovered |
| Lens uncovered (12.7 KB frames) | 37–78 % loss again |
| 2-minute light monitoring | 0 % loss, 7–10 fps |
| Heavy load, then light monitoring | Throughput 4–6 KB/s during load; 0–15 % loss after |
| **Camera off, 60 page loads** | **129 KB/s, 0 % loss** (but this lasted only 5 s, see Phase 3) |
| XCLK 5 MHz under load | 78 KB/s at first, then 1 KB/s and 87 % loss a few minutes later |

The covered/uncovered result looked like "more image data = worse", but the frames differed by
only 4 KB, so that explanation didn't hold up.

### Phase 3: soak tests, one variable at a time

All at VGA, camera on unless noted, from a fresh boot. "After 30 s" is the range over the
remaining nine 30-second windows.

| # | Configuration | First 30 s | After 30 s | Ping loss after 30 s |
|---|---|---|---|---|
| 1 | Baseline: XCLK 8 MHz, default Wi-Fi | 63.5 KB/s | 10.6–21.2 KB/s | 0–43 % |
| 2 | Wi-Fi AMPDU (frame aggregation) off | 37.2 KB/s | 0–10.5 KB/s | 14–87 % |
| 3 | 802.11b only | car could not join (router refuses 11b-only clients, reason 203) | | |
| 4 | QVGA (320×240, 20 fps) | 39.0 KB/s | 0–2.4 KB/s | 47–99 % |
| 5 | VGA + 600 dummy lines (5.2 fps) | 50.8 KB/s | 3.5–18.1 KB/s | 18–60 % |
| 6 | **Camera off** | 58.1 KB/s | **0–1.5 KB/s** | **71–100 %** |
| 7 | Camera off + heartbeat log | 60.3 KB/s | 1.5–13.9 KB/s | 14–58 % |
| 8 | Camera off, Wi-Fi power save off | 54.1 KB/s | 0–3.7 KB/s | 27–86 % |
| 9 | **Camera off, TX power 8 dBm** | 141 KB/s | **143–150 KB/s** | **0 %** |
| 10 | **Camera on (8 MHz), TX 8 dBm** | 123 KB/s | **126–142 KB/s** | **0 %** |
| 11 | Camera on, XCLK 20 MHz, TX 8 dBm | 0 KB/s | 0–0.7 KB/s | 18–65 % |
| 12 | Camera on (8 MHz), TX 13 dBm | 78 KB/s | 77–104 KB/s | 11–21 % |

Run 6 is the key one: **the camera is not required for the collapse.** The Phase 2 "camera off
is fine" result lasted only 5 s, inside the 30 s window where everything looks fine, so it
proved nothing. Run 7 rules out running out of internal RAM: free internal RAM stayed at
~215 KB (minimum 171 KB), RSSI at −48 … −50 dBm, and there were no crashes or disconnects.
Runs 9–12 show the two separate causes.

### Image lines

Thin yellow/blue horizontal lines (1–2 pixel rows, different rows in every frame) appeared in
snapshots at both 20 MHz and 8 MHz with full TX power. With TX at 8 dBm, four snapshots taken
under load showed none. The lighting differed between the two sets (evening), so this
comparison isn't perfectly controlled, but it points to the transmitter as the source of the
lines as well.

**Update (streaming step):** the lines are not gone. In a darker evening scene, with TX at 8 dBm,
snapshots and stream frames again showed a few thin yellow/blue rows that move from frame to
frame (the earlier clean set was brighter). So low TX power reduces them, or the brighter scene
hid them; whether the transmitter is the source is still open. A controlled test would compare
TX power levels in the same, fixed lighting.

## Interpretation

What the data supports:

- **Transmitting at high power for long periods breaks the link on this board.** The effect
  grows with power (20 dBm collapses, 13 dBm ~15 % loss, 8 dBm clean). It takes ~30 s to
  develop and recovers once the load stops.
- **The running camera adds a second, independent disturbance** that scales with its clock:
  10 MHz and up break the link even at 8 dBm.
- Both look like **noise coupling between the radio and the rest of the board**: TX bursts
  (~200+ mA) disturbing the 3.3 V supply, and the camera's clocked signals disturbing the
  radio. This fits the other observations: worse on USB power, worse with the camera's extra
  current, and frame lines that disappear at low TX power.

What it rules out (each tested on its own): CPU load, task and interrupt placement, Wi-Fi power
save, frame aggregation, frame size, frame rate, sensor drive strength, memory exhaustion,
crashes, the router and the test client's network.

Not proven: the exact physical path. Confirming it would need an oscilloscope on the 3.3 V rail
during TX bursts, or a spectrum analyser near the camera ribbon.

## Lessons

- **Test long enough.** Most configurations look fine for 30 s. A control that is shorter than
  the failure's onset time proves nothing.
- **Run the control before blaming the new part.** Several hours went into camera settings
  before the camera-off soak (run 6) showed the main problem was elsewhere.
- **Change one thing at a time**, from a fresh boot, with the same load.
- **Wi-Fi driver settings persist in NVS flash.** After the 11b-only test, removing the code
  wasn't enough: the car kept the setting until the protocol was explicitly set back to b/g/n.
- **The camera can't be reset from the ESP32 on this board.** After standby or a hang, only a
  power cycle brings it back.

## Open questions

- **Range at 8 dBm**: fine in the same room (RSSI −48 dBm). Driving through other rooms or
  outdoors may need a little more power; 13 dBm was usable but lossy.
- **Video streaming** (next step) sends continuously; it should be re-checked with the soak test.
- Whether a better supply (e.g. extra decoupling on the 3.3 V rail) or a ferrite on the camera
  ribbon would allow full TX power and a faster camera clock.
