#include <Arduino.h>
#include "driver/gpio.h"

#define PIN_LED 2

struct Line { const char *name; gpio_num_t pin; };

static const Line lines[] = {
  {"D+", GPIO_NUM_25},
  {"D-", GPIO_NUM_26},
  {"Mac VBUS", GPIO_NUM_27},
  {"badge VBUS", GPIO_NUM_14},
};

static bool expected_link(int a, int b) { return a >= 2 && b >= 2; }

static void release_all() {
  for (const Line &l : lines) {
    gpio_set_direction(l.pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(l.pin, GPIO_PULLDOWN_ONLY);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  for (const Line &l : lines) gpio_reset_pin(l.pin);
}

void loop() {
  String report;
  for (int i = 0; i < 4; i++) {
    release_all();
    gpio_set_level(lines[i].pin, 1);
    gpio_set_direction(lines[i].pin, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_drive_capability(lines[i].pin, GPIO_DRIVE_CAP_0);
    delay(2);
    if (!gpio_get_level(lines[i].pin)) {
      report += String(lines[i].name) + " shorted to GND; ";
      continue;
    }
    for (int j = i + 1; j < 4; j++) {
      bool linked = gpio_get_level(lines[j].pin);
      if (linked && !expected_link(i, j)) report += String(lines[i].name) + " touches " + lines[j].name + "; ";
      if (!linked && expected_link(i, j)) report += "VBUS jumper missing; ";
    }
  }
  release_all();
  bool pass = report.length() == 0;
  Serial.println(pass ? String("SAFE") : "NOT SAFE: " + report);
  digitalWrite(PIN_LED, pass || millis() % 300 < 150);
  delay(500);
}
