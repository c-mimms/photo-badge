#include <Arduino.h>
#include "driver/gpio.h"

static bool healthy(gpio_num_t pin) {
  gpio_reset_pin(pin);
  gpio_set_direction(pin, GPIO_MODE_INPUT_OUTPUT);
  gpio_set_drive_capability(pin, GPIO_DRIVE_CAP_0);
  gpio_set_pull_mode(pin, GPIO_FLOATING);
  gpio_set_level(pin, 1); delay(2); bool high = gpio_get_level(pin);
  gpio_set_level(pin, 0); delay(2); bool low = !gpio_get_level(pin);
  gpio_set_direction(pin, GPIO_MODE_INPUT);
  gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY); delay(2); bool up = gpio_get_level(pin);
  gpio_set_pull_mode(pin, GPIO_PULLDOWN_ONLY); delay(2); bool down = !gpio_get_level(pin);
  Serial.printf("pin %d: drive high %d, drive low %d, pull up %d, pull down %d\n", pin, high, low, up, down);
  return high && low && up && down;
}

void setup() {
  Serial.begin(115200);
}

void loop() {
  bool a = healthy(GPIO_NUM_25);
  bool b = healthy(GPIO_NUM_26);
  Serial.println(a && b ? "BOTH OK" : "PROBLEM");
  delay(1000);
}
