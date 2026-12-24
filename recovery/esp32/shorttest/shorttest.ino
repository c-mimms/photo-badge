#include <Arduino.h>
#include "driver/gpio.h"

#define PIN_LED 2

struct Line { const char *name; gpio_num_t pin; bool has_resistor; };

static const Line lines[] = {
  {"D+", GPIO_NUM_25, false},
  {"D-", GPIO_NUM_26, false},
  {"VBUS", GPIO_NUM_27, false},
  {"CC1", GPIO_NUM_32, true},
  {"CC2", GPIO_NUM_33, true},
};
static const int COUNT = sizeof(lines) / sizeof(lines[0]);

static void idle(gpio_num_t pin, gpio_pull_mode_t pull) {
  gpio_set_direction(pin, GPIO_MODE_INPUT);
  gpio_set_pull_mode(pin, pull);
}

static String check(bool &shorted, bool &missing) {
  String report;
  shorted = missing = false;
  for (int i = 0; i < COUNT; i++) {
    for (int j = 0; j < COUNT; j++) idle(lines[j].pin, GPIO_PULLDOWN_ONLY);
    gpio_num_t pin = lines[i].pin;
    gpio_set_level(pin, 1);
    gpio_set_direction(pin, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_drive_capability(pin, GPIO_DRIVE_CAP_0);
    delay(2);
    if (!gpio_get_level(pin)) {
      report += String("SHORT: ") + lines[i].name + " to GND\n";
      shorted = true;
    } else {
      for (int j = i + 1; j < COUNT; j++) {
        if (gpio_get_level(lines[j].pin)) {
          report += String("SHORT: ") + lines[i].name + " to " + lines[j].name + "\n";
          shorted = true;
        }
      }
    }
    idle(pin, GPIO_PULLDOWN_ONLY);
  }
  for (int i = 0; i < COUNT; i++) {
    if (!lines[i].has_resistor) continue;
    idle(lines[i].pin, GPIO_PULLUP_ONLY);
    delay(2);
    if (gpio_get_level(lines[i].pin)) {
      report += String("NOT CONNECTED: ") + lines[i].name + "\n";
      missing = true;
    }
    idle(lines[i].pin, GPIO_FLOATING);
  }
  return report.length() ? report : String("PASS\n");
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  for (const Line &line : lines) gpio_reset_pin(line.pin);
}

void loop() {
  static String last;
  static uint32_t printed = 0;
  bool shorted, missing;
  String report = check(shorted, missing);

  if (report != last || millis() - printed > 3000) {
    Serial.print(report);
    Serial.println("---");
    last = report;
    printed = millis();
  }

  uint32_t period = shorted ? 150 : 1000;
  digitalWrite(PIN_LED, (!shorted && !missing) || millis() % period < period / 2);
  delay(20);
}
