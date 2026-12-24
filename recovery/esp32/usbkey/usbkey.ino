#include <Arduino.h>
#include "driver/gpio.h"
#include "soc/gpio_struct.h"
#include "esp_cpu.h"

#define PIN_DP 25
#define PIN_DM 26
#define PIN_BUTTON 0
#define PIN_LED 2

#define KEY 0x16EF
#define CPU_MHZ 240
#define CLK_LOW_CYCLES ((uint32_t)(9.625f * CPU_MHZ))
#define CLK_HIGH_CYCLES ((uint32_t)(9.667f * CPU_MHZ))
#define PAD_HIGH_CYCLES ((uint32_t)(11.21f * CPU_MHZ))
#define PAD_LOW_CYCLES ((uint32_t)(7.0f * CPU_MHZ))

#define DP_MASK (1u << PIN_DP)
#define DM_MASK (1u << PIN_DM)

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static uint32_t edge;
static uint32_t low_run;
static bool answered;
#define ANSWER_SAMPLES 20
#define FRAMES_PER_BLOCK 4

static inline void IRAM_ATTR pin_write(uint32_t mask, bool high) {
  if (high) GPIO.out_w1ts = mask;
  else GPIO.out_w1tc = mask;
}

static inline void IRAM_ATTR wait_cycles(uint32_t cycles) {
  while (esp_cpu_get_cycle_count() - edge < cycles) {}
  edge += cycles;
}

static uint16_t IRAM_ATTR send_frame(bool swapped) {
  const uint32_t clock = swapped ? DP_MASK : DM_MASK;
  const uint32_t data = swapped ? DM_MASK : DP_MASK;
  uint16_t seen = 0;
  portENTER_CRITICAL(&lock);
  edge = esp_cpu_get_cycle_count();
  for (int bit = 15; bit >= 0; bit--) {
    pin_write(data, (KEY >> bit) & 1);
    pin_write(clock, false);
    wait_cycles(CLK_LOW_CYCLES);
    pin_write(clock, true);
    seen = (seen << 1) | ((GPIO.in & data) ? 1 : 0);
    wait_cycles(CLK_HIGH_CYCLES);
    if (swapped) continue;
    if (GPIO.in & clock) {
      low_run = 0;
    } else if (++low_run >= ANSWER_SAMPLES) {
      answered = true;
    }
  }
  wait_cycles(PAD_HIGH_CYCLES);
  pin_write(clock, false);
  wait_cycles(PAD_LOW_CYCLES);
  pin_write(clock, true);
  portEXIT_CRITICAL(&lock);
  return seen;
}

static void release_pins() {
  for (int pin : {PIN_DP, PIN_DM}) {
    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode((gpio_num_t)pin, GPIO_PULLDOWN_ONLY);
  }
}

static void drive_pins() {
  for (int pin : {PIN_DP, PIN_DM}) {
    gpio_set_level((gpio_num_t)pin, 1);
    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_drive_capability((gpio_num_t)pin, GPIO_DRIVE_CAP_0);
  }
}

static bool line_pulled_up(uint32_t mask) {
  for (int i = 0; i < 20; i++) {
    if (!(GPIO.in & mask)) return false;
    delayMicroseconds(10);
  }
  return true;
}

static void watch_lines() {
  static uint32_t window = 0, samples = 0, dp = 0, dm = 0;
  static int last_dp = -1, last_dm = -1;
  uint32_t in = GPIO.in;
  samples++;
  dp += (in >> PIN_DP) & 1;
  dm += (in >> PIN_DM) & 1;
  if (millis() - window < 100) return;
  int dp_pct = 100ULL * dp / samples, dm_pct = 100ULL * dm / samples;
  if (abs(dp_pct - last_dp) > 10 || abs(dm_pct - last_dm) > 10) {
    Serial.printf("%lu ms: D+ high %d%%, D- high %d%%\n", millis(), dp_pct, dm_pct);
    last_dp = dp_pct;
    last_dm = dm_pct;
  }
  window = millis();
  samples = dp = dm = 0;
}

static void send_block(bool swapped) {
  drive_pins();
  low_run = 0;
  for (int i = 0; i < FRAMES_PER_BLOCK; i++) send_frame(swapped);
  pin_write(DP_MASK | DM_MASK, false);
  release_pins();
  delayMicroseconds(100);
}

static bool attach_after(uint32_t wait_ms) {
  uint32_t start = millis();
  do {
    if (line_pulled_up(DP_MASK)) return true;
  } while (millis() - start < wait_ms);
  return false;
}

static void self_test() {
  drive_pins();
  uint16_t normal = send_frame(false);
  uint16_t swapped = send_frame(true);
  release_pins();
  Serial.printf("self test: sent 0x%04X, read back 0x%04X and 0x%04X swapped\n", KEY, normal, swapped);
}

static bool button_pressed() {
  static bool was_down = false;
  bool down = digitalRead(PIN_BUTTON) == LOW;
  bool pressed = down && !was_down;
  if (down != was_down) delay(30);
  was_down = down;
  return pressed;
}

static bool sending = false;
static bool heard = false;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  gpio_reset_pin((gpio_num_t)PIN_DP);
  gpio_reset_pin((gpio_num_t)PIN_DM);
  release_pins();
  setCpuFrequencyMhz(CPU_MHZ);
  delay(200);
  self_test();
  Serial.println("ready: press BOOT to start or stop sending");
}

void loop() {
  static bool swapped = false, dm_reported = false;
  if (Serial.read() == 't') self_test();
  if (button_pressed()) {
    sending = !sending;
    heard = false;
    dm_reported = false;
    Serial.printf("%lu ms: %s\n", millis(), sending ? "sending both wire orders" : "stopped");
  }
  if (!sending) {
    digitalWrite(PIN_LED, heard && millis() % 200 < 100);
    watch_lines();
    return;
  }

  digitalWrite(PIN_LED, HIGH);
  swapped = !swapped;
  answered = false;
  send_block(swapped);
  bool attached = attach_after(answered ? 1500 : 0);
  if (!dm_reported && line_pulled_up(DM_MASK)) {
    Serial.printf("%lu ms: D- is pulled up, the data wires may be crossed\n", millis());
    dm_reported = true;
  }
  if (attached) {
    Serial.printf("%lu ms: ANSWER, D+ pulled up after %s order, D- low %s\n", millis(),
                  swapped ? "swapped" : "normal", answered ? "seen" : "not seen");
    sending = false;
    heard = true;
  }
}
