# Koku Sensor — Specification

Status: agreed design, 2026-11-27. Built for TÜBİTAK 2204-B (Ortaokul Öğrencileri Araştırma Projeleri).
Numbers marked *initial* are starting values to tune on the mock-up. Items marked **UNVERIFIED** still need checking.

## 1. Research questions

- **Main (RQ1):** Does switching on a window exhaust fan *when the sensors detect smell* shorten how long the bathroom smells, compared with a fan on a fixed timer?
- **Supporting (RQ2):** When and why does the bathroom smell? How does smell relate to time of day, number of visits and cleaning times?
- **Future work, not in scope:** RSSI-based auto-mapping, and measuring how accurately the system finds the source.

Metrics for RQ1, per smell event:
- **Duration:** minutes from event start until every sensor is back under its threshold.
- **Peak:** the highest index reached.
- **Area under the curve:** index above baseline × time.

## 2. Hard rules

- **No cameras, no microphones and no images of any kind** in the bathroom. Visits are counted only with a PIR sensor and a door reed switch.
- No scent or chemical sprays, and no ozone or UV.
- No student-made mains (220 V) wiring. Everything after the wall adapter runs at 12 V or lower.
- Pucks are mounted out of students' reach, about 1.8–2.0 m high.

## 3. Site

- One room per bathroom, about 4 × 6 m, with **5 stalls in a row along the top wall**.
- Windows sit above **stall 1 (top-left)** and **stall 5 (top-right)**. Both are always open.
- Door and sinks are assumed to be on the bottom wall. Their exact positions are set in the floor-plan editor.
- There is one wall power socket, used for the hub.
- The system is built for **2 bathrooms** (both girls' and boys'): 2 hubs and 10 pucks.

```
 ┌──[win]──────────────────[win]──┐
 │ S1  │ S2  │ S3  │ S4  │ S5     │   P = puck on stall wall (~1.9 m)
 │ P1  │ P2  │ P3  │ P4  │ P5     │   F = 12 V exhaust fan in one window
 │                                │   H = hub (wall socket), door light at entrance
 │                                │
 │      sinks          H          │
 └────────────[door]──────────────┘
```

## 4. Hardware

### 4.1 Puck (×5 per bathroom, budget ≤ ₺1.5k each)

| Part | Role | Approx. ₺ |
|---|---|---|
| ESP32-C3 board (e.g. SuperMini) | MCU + ESP-NOW radio | ~200 |
| Sensirion **SGP40** | VOC index, 10 s low-power mode | ~500 **UNVERIFIED** |
| Sensirion SHT40 | Temperature and humidity (used to compensate SGP40 readings) | ~150 |
| 18650 cell + holder | Power | ~200 |
| USB-C Li-ion charger (TP4056-class) + low-Iq 3.3 V LDO | Charging and regulation | ~100 |
| 3D-printed vented case | Mounting, splash protection | ~50 |

- Target battery life is **months** per charge. The SGP40 in its 10 s low-power mode draws about 0.4 mA on average (estimate). See [Sensirion gas-index-algorithm](https://github.com/Sensirion/gas-index-algorithm).
- Cheap ESP32-C3 boards often have a power LED and a high-quiescent regulator, which can dominate sleep current. Remove the LED and **measure real sleep current** before trusting any battery estimate.
- The SGP40 was chosen over the SGP41 because the SGP41 needs 1 s sampling with its heater always on, which gives about 3–4 weeks per cell ([SGP41 datasheet](https://www.farnell.com/datasheets/3676944.pdf)). The SGP41's NOx reading doesn't matter for bathroom smells.
- **UNVERIFIED:** how strongly the SGP40 responds to ammonia and hydrogen sulfide. Phase 1 tests this first.

### 4.2 Hub (×1 per bathroom, budget ≤ ₺5k)

| Part | Role | Approx. ₺ |
|---|---|---|
| ESP32-S3 dev board | ESP-NOW receiver, Wi-Fi, BLE, logic | ~400 |
| MQ-137 | Ammonia (relative) | ~620 ([Robotistan](https://www.robotistan.com/mq137-ammonia-detection-sensor)) |
| MQ-136 | Hydrogen sulfide (relative). Mounted **low**, because H₂S is heavier than air | ~540 ([Görsu](https://gorsuelektronik.com/tr-urun-mq-136-hidrojen-sulfur-gazi-algilama-sensoru-modulu)) |
| Sensirion SCD41 | CO₂, temperature, humidity | ~1,320 ([direnc.net](https://www.direnc.net/scd41-gaz-sensor-modulu), was out of stock) |
| PIR sensor | Occupancy. Aimed at the entrance or sinks, never into stalls | ~60 |
| Door reed switch | Visit count | ~40 |
| microSD module | Offline buffer | ~50 |
| 12 V 2 A wall adapter + 5 V buck | Power. The MQ heaters need 5 V at ~150 mA each | ~280 |
| Logic-level MOSFET module + flyback diode | Fan switching | ~50 |
| 12 V exhaust fan (120–140 mm) + window bracket | Ventilation | ~250 |
| Red/green LED (or WS2812) at the entrance | Door status light | ~50 |
| 3D-printed case | — | ~100 |

- Estimated total is about **₺3.8k**, within the ₺5k budget.
- MQ sensors are cross-sensitive and depend on humidity and temperature. They also need a burn-in of roughly 24–48 h and a warm-up after each power-on. **Report relative changes only** ("3× above baseline"), never absolute ppm.

## 5. Communication

```
Puck ──ESP-NOW──▶ Hub ──Wi-Fi (MAC-whitelisted)──▶ Supabase ──▶ Dashboard / Telegram
                   │
                   ├── SD card (always logs)
                   └── BLE GATT ──▶ Web Bluetooth page (offline download)
```

### 5.1 Puck → hub (ESP-NOW, unicast to hub MAC)

```c
struct PuckReport {      // packed, little-endian
  uint8_t  version;      // = 1
  uint8_t  puck_id;      // 1..5
  uint16_t seq;          // wraps
  uint16_t voc_index;    // Sensirion VOC index (baseline ≈ 100)
  uint16_t sraw_voc;     // raw ticks, for later analysis
  int16_t  temp_c_x100;
  uint16_t rh_x100;
  uint16_t batt_mv;
  uint8_t  flags;        // bit0 = "jump" (sent early), bit1 = low battery
};
```

- The puck samples every 10 s and sends **every 60 s**. It sends **immediately** when `voc_index` has risen ≥ 30 since its last send (*initial*).
- The puck never listens for messages, so its radio is only on to transmit.
- The hub timestamps every report on arrival. Pucks keep no clock.

### 5.2 Hub → cloud

- Batches are uploaded every 60 s over Supabase REST. Upload is **insert-only**: the hub's key has a row-level-security policy that allows only `insert` into `readings`, `events` and `visits`.
- When there is no network, rows queue on the SD card and upload when the connection returns. Each row has a `(hub_id, seq)` key, so a retry never duplicates a row.

### 5.3 Network plan

1. The school IT or MEB network administrator whitelists the hub's MAC address on the EBA captive portal.
2. If that's refused, the hub runs **offline**:
   - The door light still works.
   - Data is downloaded over **BLE** from a Web Bluetooth page. That page works in Chrome on Android; iOS Safari does not support Web Bluetooth.
   - There are no Telegram alerts in this mode.

## 6. Hub logic

### 6.1 Baselines

- **Pucks:** the SGP40 VOC index is already baseline-adapted (≈100 means normal).
- **MQ sensors:** a rolling 24 h median of the sensor resistance Rs gives the baseline R0. The ratio `Rs/R0` is stored.

### 6.2 Smell events (*initial* thresholds)

- **Start** an event when any puck has `voc_index ≥ 150` for 2 consecutive reports, **or** an MQ `R0/Rs ≥ 2.0` for 60 s.
- **End** it when every puck is `< 120` and every MQ is `< 1.3` for 5 min.
- **Gas label:** NH₃ if MQ-137 rose most, H₂S if MQ-136 rose most, otherwise "VOC/genel".

### 6.3 Source

- The candidate source is the puck with the largest peak of `voc_index − 100` during the event.
- When two pucks are within 10 % of each other, the one whose rise started earlier wins.
- The dashboard draws a heatmap from inverse-distance-weighted puck values on the floor plan.

### 6.4 Fan modes (set per bathroom by the experiment schedule)

| Mode | Behaviour |
|---|---|
| `off` | Fan never runs (calibration only) |
| `timer` | 10 min at the start of every hour during school hours (*initial*) |
| `sensor` | On at event start, off at event end. Runs at least 3 min and at most 30 min |

### 6.5 Door light

- Green means no event.
- Red means an event is active.
- Blinking means a puck has been silent for more than 10 min, or a battery is low.

## 7. Alerts and human check (Telegram)

- Telegram alerts work only when the hub is online.
- At event start, the bot posts to the cleaner: `Kız WC · Kabin 3 · Amonyak · güçlü · 10:42`.
- The message has inline buttons. The first asks **"Koku şiddeti?" 1–5**. The second asks **"Kaynak neresiydi?" Kabin 1–5 / Lavabo / Çöp / Bulamadım**.
- The bot's callbacks go to a Supabase Edge Function, which saves them as a `feedback` row.
- The cleaner is a study participant, so their **signed voluntary consent form** is kept on file.

## 8. Data model (Supabase / Postgres)

```
bathrooms(id, name, floorplan_json)
devices(id, bathroom_id, kind['hub','puck'], label, x_m, y_m, height_m, mac)
readings(hub_id, seq, ts, device_id, voc_index, sraw, temp_c, rh, batt_mv,
         nh3_ratio, h2s_ratio, co2_ppm)        -- unique(hub_id, seq)
events(id, bathroom_id, started_at, ended_at, gas_label, source_device_id,
       peak, auc, fan_mode)
visits(hub_id, seq, ts, bathroom_id, kind['door','pir'])
feedback(id, event_id, intensity_1_5, source_label, answered_at)
schedule(bathroom_id, week_start, fan_mode)    -- drives the crossover experiment
```

## 9. Dashboard (web, Turkish first; English optional)

Built in this order:

1. **Floor-plan editor:** a 4 × 6 m grid. Place stalls, sinks, door and windows from a template, then drag pucks to their positions. The result is saved to `bathrooms.floorplan_json` and `devices`.
2. **Live map:** heatmap plus each puck's state and the fan state.
3. **Event log:** time, bathroom, source, gas, peak, duration and cleaner rating.
4. **Device health:** battery level, last report time and signal for each device.
5. **Experiment page:** which mode each bathroom is in this week, plus duration, peak and AUC by mode.
6. **Weekly report:** smell vs hour of day vs visits vs cleaning times.

Hosting: static site (Vercel or GitHub Pages) reading Supabase with a read-only key.
The offline **BLE download page** is a separate single HTML file using Web Bluetooth.

## 10. Experiment

- **Pilot (Dec–Jan):** one bathroom. Validate the sensors, then run alternating `timer` and `sensor` days.
- **Main (after 10 Feb, until the exhibition):** two bathrooms with a weekly swap (crossover):

| Week | Bathroom A | Bathroom B |
|---|---|---|
| 1 | sensor | timer |
| 2 | timer | sensor |
| … | swap | swap |

- Run 4–6 weeks. Compare event duration, peak and AUC by mode, and report the spread, not just the averages.
- Record cleaning times manually, or have the cleaner tap a "temizlendi" Telegram button. That button is optional.

## 11. Permissions and deadlines

- **Application deadline: 10 Feb 2027, 17:30**, submitted through TYBS by the advisor teacher ([TÜBİTAK 2204-B](https://tubitak.gov.tr/tr/yarismalar/icerik-ortaokul-ogrencileri-arastirma-projeleri-yarismasi)).
- The report is 2–20 pages on the official template. Per the 2025-26 call text, results do not appear to be required at application ([call text](https://tubitak.gov.tr/sites/default/files/2025-10/2204_B_cagri_metni_2025-2026_web.pdf)). **UNVERIFIED for 2026-27.**
- Already in hand:
  - Principal's written permission.
  - The permissions the team states it has.
- To keep on file:
  - The cleaner's voluntary consent form.
  - Whether MEB Araştırma İzni is needed for anonymous PIR and door counting. If unsure, ask 2204b@tubitak.gov.tr.
- A missing essential permission means elimination.

## 12. Open risks

| Risk | Check |
|---|---|
| SGP40 barely reacts to NH₃ or H₂S | Phase 1 bench test with diluted household ammonia and a sealed egg sample, under teacher supervision |
| Real puck sleep current far above estimate | Measure with a multimeter or µCurrent in Phase 1 |
| ESP-NOW range through stall walls | Phase 2 RSSI check at all 5 positions |
| MQ drift or humidity swings | Use ratios only, a 24 h median baseline and RH logging |
| Open windows dilute everything | Already the baseline condition, and identical in both experiment modes |
| MAC whitelist refused | Offline mode (§5.3) |
