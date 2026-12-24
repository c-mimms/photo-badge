#include <Arduino.h>
#include "driver/gpio.h"

#define PIN_LED 2

struct Wire { const char *name; gpio_num_t from; gpio_num_t to; };

static const Wire wires[] = {
  {"D+", GPIO_NUM_25, GPIO_NUM_32},
  {"D-", GPIO_NUM_26, GPIO_NUM_33},
  {"VBUS", GPIO_NUM_27, GPIO_NUM_14},
};
static const int COUNT = sizeof(wires) / sizeof(wires[0]);

static bool arrives(gpio_num_t from, gpio_num_t to) {
  gpio_set_level(from, 1);
  delay(2);
  bool high = gpio_get_level(to);
  gpio_set_level(from, 0);
  delay(2);
  return high && !gpio_get_level(to);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  for (const Wire &w : wires) {
    gpio_reset_pin(w.from);
    gpio_reset_pin(w.to);
    gpio_set_direction(w.from, GPIO_MODE_OUTPUT);
    gpio_set_drive_capability(w.from, GPIO_DRIVE_CAP_0);
    gpio_set_level(w.from, 0);
    gpio_set_direction(w.to, GPIO_MODE_INPUT);
    gpio_set_pull_mode(w.to, GPIO_PULLDOWN_ONLY);
  }
}

void loop() {
  bool all = true;
  String report;
  for (int i = 0; i < COUNT; i++) {
    bool ok = arrives(wires[i].from, wires[i].to);
    all &= ok;
    report += String(wires[i].name) + (ok ? " ok  " : " BROKEN  ");
    for (int j = 0; j < COUNT; j++) {
      if (j != i && arrives(wires[i].from, wires[j].to)) {
        report += String("CROSSED: ") + wires[i].name + " reaches " + wires[j].name + "  ";
        all = false;
      }
    }
  }
  Serial.println(report);
  digitalWrite(PIN_LED, all || millis() % 1000 < 500);
  delay(1000);
}
