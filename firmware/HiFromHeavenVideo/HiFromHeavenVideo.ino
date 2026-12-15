// Hi from Heaven
// An interactive gravestone: when a hand comes within about 10 cm of the
// ultrasonic sensor, the TTGO T-Display wakes up and plays a short clip of a
// grandfather greeting you. The screen turns off again after the hand leaves.

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include "GrandpaClips.h"

// ---- Pins (TTGO T-Display + HC-SR04) ----
constexpr uint8_t kTrigPin = 25;
constexpr uint8_t kEchoPin = 26;
constexpr uint8_t kBacklightPin = 4;

// ---- Display and timing settings ----
constexpr uint8_t kScreenRotation = 1;  // landscape, 240 x 135
constexpr int kWakeDistanceMm = 100;  // hand must come this close to start a clip
constexpr int kKeepAwakeDistanceMm = 130;  // wider range so small hand movements do not end a clip
constexpr uint32_t kSampleIntervalMs = 70;  // time between distance readings
constexpr uint32_t kAfterClipMs = 1400;  // wait after the hand leaves before turning the screen off
// Length of one clip, rounded up to whole milliseconds.
constexpr uint32_t kClipDurationMs = (kClipFrameCount * 1000 + kVideoFps - 1) / kVideoFps;


// The five greetings and the order they play in (one per visit).
constexpr const char* kSceneNames[kSceneCount] = {"Wave", "Smile", "Nod", "Sip tea", "Family photo"};
constexpr uint8_t kSceneOrder[kSceneCount] = {1, 0, 2, 3, 4};

// ---- State ----
TFT_eSPI screen;
alignas(4) uint16_t pixels[kVideoWidth * kVideoHeight];  // one full frame, decoded before it is sent to the screen
bool awake = false;  // true while a clip is on screen
uint8_t nearReadings = 0;  // consecutive readings with a hand in range
uint8_t orderIndex = kSceneCount - 1;  // so the first visit starts at kSceneOrder[0]
uint8_t currentScene = 0;
int shownJpeg = -1;  // JPEG currently on screen, to skip redrawing it
uint32_t lastSampleAt = 0;
uint32_t lastHandAt = 0;  // last time a hand was detected while awake
uint32_t clipStartedAt = 0;
uint32_t lastLogAt = 0;

// Called by TJpg_Decoder for each decoded block of a JPEG.
// Copies the block into the full-frame buffer instead of drawing it right away,
// so the whole frame can be pushed to the screen at once without flicker.
bool copyDecodedBlock(int16_t x, int16_t y, uint16_t width, uint16_t height, uint16_t* block) {
  if (x < 0 || y < 0 || x + width > kVideoWidth || y + height > kVideoHeight) return false;
  for (uint16_t row = 0; row < height; ++row) {
    memcpy(pixels + (y + row) * kVideoWidth + x, block + row * width, width * sizeof(uint16_t));
  }
  return true;
}

// Shows one frame of the current clip. Each clip is a timeline of JPEG indices,
// so held poses reuse the same image and the five clips fit in flash.
void showFrame(uint8_t frame) {
  const int index = pgm_read_byte(&kTimelines[currentScene][frame]);
  if (index == shownJpeg) return;  // same image as before, nothing to redraw
  shownJpeg = index;

  // Find where this JPEG starts and ends in the packed frame data.
  const uint32_t start = pgm_read_dword(kJpegOffsets + index);
  const uint32_t end = pgm_read_dword(kJpegOffsets + index + 1);
  if (TJpgDec.drawJpg(0, 0, kJpegData + start, end - start) == JDR_OK) {
    screen.pushImage(0, 0, kVideoWidth, kVideoHeight, pixels);
  } else {
    Serial.printf("Could not decode frame %d\n", index);
  }
}

// Measures distance with the HC-SR04. Returns millimetres, or -1 if there was
// no valid echo (nothing in range, or a reading closer than 2 cm).
int readDistanceMm() {
  // Send a 10 microsecond trigger pulse.
  digitalWrite(kTrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(kTrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(kTrigPin, LOW);

  // Time the echo; give up after 15 ms (about 2.5 m).
  const unsigned long durationUs = pulseIn(kEchoPin, HIGH, 15000);
  if (durationUs == 0) return -1;
  // Sound travels at 343 m/s; halve the round trip.
  const int distanceMm = (durationUs * 343 + 1000) / 2000;
  return distanceMm >= 20 ? distanceMm : -1;
}

// Wakes the screen and starts the next greeting in the order.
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

// Sets up the sensor pins, the display, and the JPEG decoder.
void setup() {
  Serial.begin(115200);
  pinMode(kTrigPin, OUTPUT);
  digitalWrite(kTrigPin, LOW);
  pinMode(kEchoPin, INPUT);
  pinMode(kBacklightPin, OUTPUT);
  digitalWrite(kBacklightPin, LOW);


  // Keep the backlight off until a hand is detected.
  screen.init();
  digitalWrite(kBacklightPin, LOW);
  screen.setRotation(kScreenRotation);
  screen.setSwapBytes(true);
  screen.fillScreen(TFT_BLACK);
  // Stop here if TFT_eSPI is not configured for the TTGO T-Display.
  if (screen.width() != kVideoWidth || screen.height() != kVideoHeight) {
    Serial.println("Display setup failed. Check TFT_eSPI Setup25_TTGO_T_Display.");
    while (true) delay(1000);
  }

  // Decode JPEGs at full size into the frame buffer.
  TJpgDec.setJpgScale(1);
  TJpgDec.setSwapBytes(false);
  TJpgDec.setCallback(copyDecodedBlock);
}

void loop() {
  // 1. Read the sensor at a fixed interval.
  uint32_t now = millis();
  if (now - lastSampleAt >= kSampleIntervalMs) {
    lastSampleAt = now;
    const int distance = readDistanceMm();
    now = millis();

    // Print the distance to the serial monitor for debugging.
    if (now - lastLogAt >= 350) {
      lastLogAt = now;
      if (distance < 0) Serial.println("Distance: no valid echo");
      else Serial.printf("Distance: %.1f cm\n", distance / 10.0f);
    }

    // While awake, keep track of the hand; while asleep, wake after
    // two readings in a row within range to ignore stray echoes.
    if (awake) {
      if (distance >= 0 && distance <= kKeepAwakeDistanceMm) lastHandAt = now;
    } else {
      const bool handNear = distance >= 0 && distance <= kWakeDistanceMm;
      nearReadings = handNear ? nearReadings + 1 : 0;
      if (nearReadings >= 2) startClip(now);
    }
  }

  // 2. Play the clip, or turn the screen off once it is done and the hand left.
  if (awake) {
    const uint32_t elapsed = now - clipStartedAt;
    const bool finished = elapsed >= kClipDurationMs;
    if (finished && now - lastHandAt >= kAfterClipMs) {
      awake = false;
      digitalWrite(kBacklightPin, LOW);
    } else {
      // Pick the frame from elapsed time; hold the last frame if the hand stays.
      const uint8_t frame = finished ? kClipFrameCount - 1 : elapsed * kVideoFps / 1000;
      showFrame(frame);
    }
  }
  delay(1);
}
