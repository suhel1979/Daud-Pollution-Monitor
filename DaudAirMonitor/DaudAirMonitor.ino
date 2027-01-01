// Daud Air Monitor • original Waveshare ESP32-S3-Touch-LCD-4.3 (N16R8) + SEN66.
// Use esp32 by Espressif Systems 4.0.0. See START_HERE.txt in this folder.
// Configure Wi-Fi, local web password and API keys on the device.
// Version 1.5: visible saved keys on-device; CPCB compatibility and diagnostics.
#include <Arduino.h>
#include "MonitorApp.h"

SET_LOOP_TASK_STACK_SIZE(16384);

void setup() { airapp::begin(); }
void loop()  { airapp::tick(); }
