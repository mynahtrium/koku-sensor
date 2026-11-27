# Koku Sensor — Build Plan

Each step ends in something you can **show working**. Don't start the next step until the check passes.
Code arrives in small, explained pieces. You should be able to explain every line to the jury.

## Phase 0 — Order and prepare (week 1, early Dec)

- [ ] Order the parts for 1 hub + 2 pucks (full list in SPEC §4).
- [ ] Ask school IT to whitelist a MAC address on the EBA portal (bring the ESP32-S3's MAC address).
- [ ] Prepare the cleaner's consent form. Decide whether to email 2204b@tubitak.gov.tr about MEB permission.
- **Check:** parts ordered, IT request sent.

## Phase 1 — Bench tests (weeks 1–2)

1. [ ] Puck reads SGP40 + SHT40 and prints the VOC index over serial. **Check:** the index rises when you breathe on it or open a marker.
2. [ ] Smell test on the SGP40, in a closed box with diluted ammonia and an egg sample. **Check:** the index rises clearly above 150. Record the curve. This is your first data figure.
3. [ ] Puck sleep current. **Check:** the measured average in mA gives a battery life of at least 1 month.
4. [ ] MQ-137 and MQ-136 on the hub, after a 24–48 h burn-in. **Check:** `R0/Rs` rises in the same smell test.

## Phase 2 — Radio and logic (weeks 2–3)

5. [ ] Puck → hub over ESP-NOW using the `PuckReport` struct. **Check:** the hub prints reports from 2 pucks.
6. [ ] Hub logs to the SD card. **Check:** after unplugging and replugging, there are no gaps or duplicate `seq` values.
7. [ ] Event detection, source selection and fan MOSFET (SPEC §6). **Check:** in the mock-up box, a smell near puck 2 → source = puck 2 and the fan turns on.
8. [ ] Door light and visit counting (PIR + reed). **Check:** the light turns red during an event and each door opening is logged.

## Phase 3 — Cloud and dashboard (weeks 3–5)

9. [ ] Supabase tables and insert-only policy (SPEC §8). **Check:** the hub uploads, and the hub's key cannot read or delete.
10. [ ] Dashboard screen 1: floor-plan editor. **Check:** the 5-stall template is saved with puck positions.
11. [ ] Screen 2: live map. Screen 3: event log. Screen 4: device health.
12. [ ] Telegram bot with rating buttons going to the `feedback` table.
13. [ ] BLE offline download page. **Check:** a CSV downloads on an Android phone.

## Phase 4 — Pilot in one bathroom (weeks 5–7, late Dec – Jan)

14. [ ] 3D-print the cases, mount 5 pucks at ~1.9 m, the hub at the socket and the fan in a window.
15. [ ] ESP-NOW signal check at all 5 positions.
16. [ ] Alternate `timer` and `sensor` days for 2+ weeks. Collect events and cleaner feedback.

## Phase 5 — Application (weeks 7–9)

17. [ ] Screens 5 and 6 using the pilot data.
18. [ ] Write the 2–20 page report (Turkish): problem, method, pilot results, planned main experiment.
19. [ ] Advisor submits through TYBS **before 10 Feb 2027, 17:30**.

## Phase 6 — Main experiment (after submission)

20. [ ] Build the second set (1 hub + 5 pucks) and install it in the other bathroom.
21. [ ] Run the 4–6 week crossover (SPEC §10), then analyse and update the poster for the exhibition.
