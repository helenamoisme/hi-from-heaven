#include <Arduino.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include "GrandpaClips.h"

// Original TTGO T-Display and the existing HC-SR04 wiring.
constexpr uint8_t kTrigPin = 25;
constexpr uint8_t kEchoPin = 26;
constexpr uint8_t kBacklightPin = 4;
constexpr uint8_t kScreenRotation = 1;
constexpr int kWakeDistanceMm = 100;
constexpr int kKeepAwakeDistanceMm = 130;
constexpr uint32_t kSampleIntervalMs = 70;
constexpr uint32_t kAfterClipMs = 1400;
constexpr uint32_t kClipDurationMs = (kClipFrameCount * 1000 + kVideoFps - 1) / kVideoFps;

constexpr const char* kSceneNames[kSceneCount] = {"Wave", "Smile", "Nod", "Sip tea", "Family photo"};
constexpr uint8_t kSceneOrder[kSceneCount] = {1, 0, 2, 3, 4};

TFT_eSPI screen;
alignas(4) uint16_t pixels[kVideoWidth * kVideoHeight];
bool awake = false;
uint8_t nearReadings = 0;
uint8_t orderIndex = kSceneCount - 1;
uint8_t currentScene = 0;
int shownJpeg = -1;
uint32_t lastSampleAt = 0;
uint32_t lastHandAt = 0;
uint32_t clipStartedAt = 0;
uint32_t lastLogAt = 0;

bool copyDecodedBlock(int16_t x, int16_t y, uint16_t width, uint16_t height, uint16_t* block) {
  if (x < 0 || y < 0 || x + width > kVideoWidth || y + height > kVideoHeight) return false;
  for (uint16_t row = 0; row < height; ++row) {
    memcpy(pixels + (y + row) * kVideoWidth + x, block + row * width, width * sizeof(uint16_t));
  }
  return true;
}

void showFrame(uint8_t frame) {
  const int index = pgm_read_byte(&kTimelines[currentScene][frame]);
  if (index == shownJpeg) return;
  shownJpeg = index;

  const uint32_t start = pgm_read_dword(kJpegOffsets + index);
  const uint32_t end = pgm_read_dword(kJpegOffsets + index + 1);
  if (TJpgDec.drawJpg(0, 0, kJpegData + start, end - start) == JDR_OK) {
    screen.pushImage(0, 0, kVideoWidth, kVideoHeight, pixels);
  } else {
    Serial.printf("Could not decode frame %d\n", index);
  }
}

int readDistanceMm() {
  digitalWrite(kTrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(kTrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(kTrigPin, LOW);

  const unsigned long durationUs = pulseIn(kEchoPin, HIGH, 15000);
  if (durationUs == 0) return -1;
  const int distanceMm = (durationUs * 343 + 1000) / 2000;
  return distanceMm >= 20 ? distanceMm : -1;
}

void startClip(uint32_t now) {
  orderIndex = (orderIndex + 1) % kSceneCount;
  currentScene = kSceneOrder[orderIndex];
  clipStartedAt = lastHandAt = now;
  nearReadings = 0;
  shownJpeg = -1;
  awake = true;
  showFrame(0);
  digitalWrite(kBacklightPin, HIGH);
  Serial.printf("Clip: %s\n", kSceneNames[currentScene]);
}

void setup() {
  Serial.begin(115200);
  pinMode(kTrigPin, OUTPUT);
  digitalWrite(kTrigPin, LOW);
  pinMode(kEchoPin, INPUT);
  pinMode(kBacklightPin, OUTPUT);
  digitalWrite(kBacklightPin, LOW);

  screen.init();
  digitalWrite(kBacklightPin, LOW);
  screen.setRotation(kScreenRotation);
  screen.setSwapBytes(true);
  screen.fillScreen(TFT_BLACK);
  if (screen.width() != kVideoWidth || screen.height() != kVideoHeight) {
    Serial.println("Display setup failed. Check TFT_eSPI Setup25_TTGO_T_Display.");
    while (true) delay(1000);
  }
  TJpgDec.setJpgScale(1);
  TJpgDec.setSwapBytes(false);
  TJpgDec.setCallback(copyDecodedBlock);
}

void loop() {
  uint32_t now = millis();
  if (now - lastSampleAt >= kSampleIntervalMs) {
    lastSampleAt = now;
    const int distance = readDistanceMm();
    now = millis();

    if (now - lastLogAt >= 350) {
      lastLogAt = now;
      if (distance < 0) Serial.println("Distance: no valid echo");
      else Serial.printf("Distance: %.1f cm\n", distance / 10.0f);
    }

    if (awake) {
      if (distance >= 0 && distance <= kKeepAwakeDistanceMm) lastHandAt = now;
    } else {
      const bool handNear = distance >= 0 && distance <= kWakeDistanceMm;
      nearReadings = handNear ? nearReadings + 1 : 0;
      if (nearReadings >= 2) startClip(now);
    }
  }

  if (awake) {
    const uint32_t elapsed = now - clipStartedAt;
    const bool finished = elapsed >= kClipDurationMs;
    if (finished && now - lastHandAt >= kAfterClipMs) {
      awake = false;
      digitalWrite(kBacklightPin, LOW);
    } else {
      const uint8_t frame = finished ? kClipFrameCount - 1 : elapsed * kVideoFps / 1000;
      showFrame(frame);
    }
  }
  delay(1);
}
