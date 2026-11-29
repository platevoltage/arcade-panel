#include "Analog.h"

Analog::Analog() {};
Analog::~Analog() {};

Adafruit_MLX90393 Analog::sensor = Adafruit_MLX90393();

Analog analog;

void Analog::begin() {
  Wire.setSCL(17);
  Wire.setSDA(16);
  //   if (!sensor.begin_I2C()) { // hardware SPI mode
  if (!sensor.begin_I2C(0x0C)) { // hardware SPI mode
    while (1) {
      Serial.println("No sensor found ... check your wiring?");
      delay(10);
    }
  }

  Serial.println("Found a MLX90393 sensor");

  sensor.setGain(MLX90393_GAIN_5X);

  // Set resolution, per axis. Aim for sensitivity of ~0.3 for all axes.
  sensor.setResolution(MLX90393_X, MLX90393_RES_19);
  sensor.setResolution(MLX90393_Y, MLX90393_RES_19);
  sensor.setResolution(MLX90393_Z, MLX90393_RES_16);

  // Set oversampling
  sensor.setOversampling(MLX90393_OSR_3);

  // Set digital filtering
  sensor.setFilter(MLX90393_FILTER_1);
};

// void pressButton(hid_gamepad_button_bm_t buttonIndex) {
//   player1.gp.buttons |= (1U << buttonIndex);
// }

void pressButton(hid_gamepad_button_bm_t buttonIndex) {
  player1.gp.buttons |= buttonIndex;
}

void releaseButton(hid_gamepad_button_bm_t buttonIndex) {
  player1.gp.buttons &= ~buttonIndex;
}

// void releaseButton(hid_gamepad_button_bm_t buttonIndex) {
//   // player1.gp.buttons |= (1U << buttonIndex);
//   // usb_hid.sendReport(0, &gp, sizeof(gp));
//   // delay(holdMs);

//   player1.gp.buttons &= ~(1U << buttonIndex);
//   // usb_hid.sendReport(0, &gp, sizeof(gp));
// }

#define X_ADJUST 1660
#define Y_ADJUST 100

// Raw sensor value at full stick travel, and the analog count range used by
// the HID report.
#define RAW_FULL_SCALE 18000.0f
#define ANALOG_MAX 127.0f

// Gate shapes are described by their unit-ball norm. All of these are
// homogeneous of degree 1, which lets us remap one gate radially onto another.
enum class GateShape {
  Diamond, // |x| + |y| <= 1
  Circle,  // x^2 + y^2 <= 1
  Square,  // max(|x|, |y|) <= 1
};

static float gateNorm(float x, float y, GateShape shape) {
  float ax = fabsf(x);
  float ay = fabsf(y);
  switch (shape) {
  case GateShape::Diamond:
    return ax + ay;
  case GateShape::Circle:
    return sqrtf(x * x + y * y);
  case GateShape::Square:
    return fmaxf(ax, ay);
  }
  return 0.0f;
}

// Radially remap a point from the physical gate to the desired analog shape.
// Directions and relative distance from center are preserved; samples outside
// the physical gate are clamped to its boundary.
static void remapGate(float &x, float &y, GateShape from, GateShape to) {
  float source = gateNorm(x, y, from);
  if (source > 0.0f) {
    float scale = fminf(source, 1.0f) / gateNorm(x, y, to);
    x *= scale;
    y *= scale;
  }
}

void Analog::task() {

  sensors_event_t event;
  sensor.getEvent(&event);

  float xRawAdjusted = event.magnetic.x + X_ADJUST;
  float yRawAdjusted = -event.magnetic.y + Y_ADJUST;

  // Normalize to [-1, 1] using the same scale the raw values always used.
  float nx = xRawAdjusted / RAW_FULL_SCALE;
  float ny = yRawAdjusted / RAW_FULL_SCALE;

  // Square restrictor, mapped to a circular analog range.
  remapGate(nx, ny, GateShape::Diamond, GateShape::Circle);

  int16_t x = (int16_t)lroundf(nx * ANALOG_MAX);
  int16_t y = (int16_t)lroundf(ny * ANALOG_MAX);

  if (x > 127)
    x = 127;
  else if (x < -128)
    x = -128;
  if (y > 127)
    y = 127;
  else if (y < -128)
    y = -128;

  player1.gp.x = x;
  player1.gp.y = y;

  player2.gp.x = x;
  player2.gp.y = y;

  if (x > 100) {
    player1.gp.hat = GAMEPAD_HAT_RIGHT;
    player2.gp.hat = GAMEPAD_HAT_RIGHT;
  } else {
    player1.gp.hat = GAMEPAD_HAT_CENTERED;
    player2.gp.hat = GAMEPAD_HAT_CENTERED;
  }

  if (event.magnetic.z < 0) {
    pressButton(GAMEPAD_BUTTON_TL2);
  } else {
    releaseButton(GAMEPAD_BUTTON_TL2);
  }

  // if (abs(event.magnetic.x) > 5000 || abs(event.magnetic.y) > 5000) {
  Serial.print("X: ");
  Serial.print(x);
  Serial.print(" / ");
  Serial.print(xRawAdjusted);
  Serial.print(" \tY: ");
  Serial.print(y);
  Serial.print(" / ");
  Serial.print(yRawAdjusted);
  Serial.print(" \tZ: ");
  Serial.print(event.magnetic.z);
  Serial.print(" \tT: ");
  Serial.print(event.temperature);
  Serial.println();
  // }

  // if (event.magnetic.z == 0) {
  // if (!sensor.getEvent(&event)) {
  //   Serial.println("Sensor read failed, reinitializing");
  //   rp2040.reboot();
  // }
  // Serial.println("should reset");
  // }
};