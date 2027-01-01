# Third-party notices

The firmware's original code and documentation are subject to the project's
[personal-use license](LICENSE). The following third-party materials keep their
separate licenses:

- **Inter font assets** — Copyright The Inter Project Authors. Licensed under
  the SIL Open Font License 1.1; see
  [Inter-OFL.txt](DaudAirMonitor/extras/Inter-OFL.txt). Packed glyphs appear in
  `Type.h` and `ClockType.h`.
- **QR Code generator** — Copyright Project Nayuki; MIT License, preserved in
  [RoomQR.c](DaudAirMonitor/src/qr/RoomQR.c) and
  [RoomQR.h](DaudAirMonitor/src/qr/RoomQR.h).
- **jsmn** — Copyright (c) 2010 Serge Zaitsev; MIT License, preserved in
  [jsmn.h](DaudAirMonitor/src/json/jsmn.h).

Arduino-ESP32 and its libraries are installed separately through the Arduino
Boards Manager and remain subject to their upstream licenses.

Optional outdoor-data services have their own terms of use: WAQI, CPCB via
data.gov.in, Open-Meteo/CAMS, and IP geolocation. Users supply their own API
keys where required. Provider access, quotas and availability may change.
