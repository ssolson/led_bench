/*
 * LED Desk Controller for Raspberry Pi Pico Zero (Arduino IDE)
 * - WS2811 RGB strip via 74AHCT125 level shifter
 * - White LED strip via IRLZ44N MOSFET (PWM dimming)
 * - EC11 rotary encoder for brightness/mode control
 *
 * Requires: Adafruit NeoPixel library
 * Board: Raspberry Pi Pico (arduino-pico core)
 *
 * If you get PIO errors, downgrade NeoPixel to v1.12.0:
 *   Library Manager -> Adafruit NeoPixel -> Select Version -> 1.12.0
 */

#include <Adafruit_NeoPixel.h>

// ============== PIN CONFIGURATION ==============
// WS2811 data pin (connects to SN74AHCT125N Pin 2 input)
#define WS2811_PIN 28

// White LED PWM pin (connects to IRLZ44N gate)
#define WHITE_PWM_PIN 29

// EC11 Encoder pins
#define ENCODER_A_PIN 10
#define ENCODER_B_PIN 11
#define ENCODER_BTN_PIN 12

// ============== LED CONFIGURATION ==============
// BTF-LIGHTING FCOB WS2811 Strip (DC24V, 720LED/m, 20IC/m)
// Each WS2811 IC controls 36 physical LEDs as ONE addressable pixel
// For 7 feet (~2.13m): 2.13m × 20 ICs/m ≈ 43 addressable pixels
#define NUM_LEDS 43

// ============== GLOBAL STATE ==============
int whiteBrightness = 0; // 0-255
int rgbBrightness = 255; // 0-255
int currentMode = 0;     // 0=off, 1=white, 2=rgb, 3=both
int rgbEffect = 0;       // 0=solid, 1=rainbow, 2=breathing

// Color presets (R, G, B)
const uint32_t COLORS[] = {
    0xFFFFFF, // White
    0xFF0000, // Red
    0x00FF00, // Green
    0x0000FF, // Blue
    0xFFA500, // Orange
    0x800080, // Purple
    0x00FFFF, // Cyan
    0xFFC0CB  // Pink
};
const int NUM_COLORS = 8;
int currentColorIdx = 0;

// Encoder state
volatile int encoderPos = 0;
int lastEncoderPos = 0;
volatile int lastA = HIGH;

// Button state
unsigned long btnHoldStart = 0;
bool btnWasPressed = false;
unsigned long lastBtnTime = 0;
const unsigned long BTN_DEBOUNCE_MS = 200;

// Effect state
int rainbowOffset = 0;
int breathingVal = 0;
int breathingDir = 1;

// Mode names for serial output
const char *MODE_NAMES[] = {"OFF", "WHITE", "RGB", "BOTH"};
const char *EFFECT_NAMES[] = {"SOLID", "RAINBOW", "BREATHING"};

// NeoPixel strip
Adafruit_NeoPixel strip(NUM_LEDS, WS2811_PIN, NEO_GRB + NEO_KHZ800);

// ============== ENCODER INTERRUPT ==============
void encoderISR()
{
  int a = digitalRead(ENCODER_A_PIN);
  int b = digitalRead(ENCODER_B_PIN);

  if (a != lastA)
  {
    if (b != a)
    {
      encoderPos++;
    }
    else
    {
      encoderPos--;
    }
    lastA = a;
  }
}

// ============== HELPER FUNCTIONS ==============

// Generate rainbow color from position (0-255)
uint32_t wheel(byte pos)
{
  if (pos < 85)
  {
    return strip.Color(255 - pos * 3, pos * 3, 0);
  }
  else if (pos < 170)
  {
    pos -= 85;
    return strip.Color(0, 255 - pos * 3, pos * 3);
  }
  else
  {
    pos -= 170;
    return strip.Color(pos * 3, 0, 255 - pos * 3);
  }
}

// Apply brightness to a color
uint32_t applyBrightness(uint32_t color, int brightness)
{
  uint8_t r = (uint8_t)(color >> 16);
  uint8_t g = (uint8_t)(color >> 8);
  uint8_t b = (uint8_t)color;

  r = (r * brightness) / 255;
  g = (g * brightness) / 255;
  b = (b * brightness) / 255;

  return strip.Color(r, g, b);
}

// Fill strip with solid color
void fillStrip(uint32_t color)
{
  uint32_t adjusted = applyBrightness(color, rgbBrightness);
  for (int i = 0; i < NUM_LEDS; i++)
  {
    strip.setPixelColor(i, adjusted);
  }
  strip.show();
}

// Turn off RGB strip
void stripOff()
{
  strip.clear();
  strip.show();
}

// Rainbow cycle effect
void rainbowCycle()
{
  for (int i = 0; i < NUM_LEDS; i++)
  {
    int pixelIndex = (i * 256 / NUM_LEDS + rainbowOffset) % 256;
    uint32_t color = wheel(pixelIndex);
    strip.setPixelColor(i, applyBrightness(color, rgbBrightness));
  }
  strip.show();
  rainbowOffset = (rainbowOffset + 1) % 256;
}

// Breathing effect
void breathingEffect(uint32_t color)
{
  breathingVal += breathingDir * 5;
  if (breathingVal >= 100)
  {
    breathingVal = 100;
    breathingDir = -1;
  }
  else if (breathingVal <= 10)
  {
    breathingVal = 10;
    breathingDir = 1;
  }

  int adjustedBrightness = (breathingVal * rgbBrightness) / 100;
  uint32_t adjusted = applyBrightness(color, adjustedBrightness);

  for (int i = 0; i < NUM_LEDS; i++)
  {
    strip.setPixelColor(i, adjusted);
  }
  strip.show();
}

// Set white LED brightness (0-255)
void setWhiteBrightness(int brightness)
{
  whiteBrightness = constrain(brightness, 0, 255);
  analogWrite(WHITE_PWM_PIN, whiteBrightness);
}

// ============== SETUP ==============
void setup()
{
  Serial.begin(115200);
  delay(1000);

  Serial.println("LED Desk Controller Starting...");
  Serial.print("WS2811 on GPIO");
  Serial.print(WS2811_PIN);
  Serial.print(", White PWM on GPIO");
  Serial.println(WHITE_PWM_PIN);
  Serial.print("Encoder: A=");
  Serial.print(ENCODER_A_PIN);
  Serial.print(", B=");
  Serial.print(ENCODER_B_PIN);
  Serial.print(", BTN=");
  Serial.println(ENCODER_BTN_PIN);

  // Initialize pins
  pinMode(ENCODER_A_PIN, INPUT_PULLUP);
  pinMode(ENCODER_B_PIN, INPUT_PULLUP);
  pinMode(ENCODER_BTN_PIN, INPUT_PULLUP);
  pinMode(WHITE_PWM_PIN, OUTPUT);

  // Set up encoder interrupt
  lastA = digitalRead(ENCODER_A_PIN);
  attachInterrupt(digitalPinToInterrupt(ENCODER_A_PIN), encoderISR, CHANGE);

  // Initialize NeoPixel strip
  strip.begin();
  strip.show(); // Initialize all pixels to off

  // Start with everything off
  setWhiteBrightness(0);
  stripOff();

  Serial.println("Controls:");
  Serial.println("  - Rotate encoder: adjust brightness");
  Serial.println("  - Short press: cycle mode (OFF->WHITE->RGB->BOTH)");
  Serial.println("  - Long press (hold): cycle RGB effect");
}

// ============== MAIN LOOP ==============
void loop()
{
  // Handle encoder rotation - adjust brightness
  int delta = encoderPos - lastEncoderPos;
  lastEncoderPos = encoderPos;

  if (delta != 0)
  {
    int step = delta * 13; // ~5% of 255

    if (currentMode == 1)
    { // White mode
      setWhiteBrightness(whiteBrightness + step);
      Serial.print("White: ");
      Serial.print((whiteBrightness * 100) / 255);
      Serial.println("%");
    }
    else if (currentMode == 2)
    { // RGB mode
      rgbBrightness = constrain(rgbBrightness + step, 0, 255);
      Serial.print("RGB: ");
      Serial.print((rgbBrightness * 100) / 255);
      Serial.println("%");
    }
    else if (currentMode == 3)
    { // Both
      setWhiteBrightness(whiteBrightness + step);
      rgbBrightness = constrain(rgbBrightness + step, 0, 255);
      Serial.print("Both: W=");
      Serial.print((whiteBrightness * 100) / 255);
      Serial.print("% RGB=");
      Serial.print((rgbBrightness * 100) / 255);
      Serial.println("%");
    }
  }

  // Handle button press
  bool btnState = (digitalRead(ENCODER_BTN_PIN) == LOW); // Active low

  if (btnState && !btnWasPressed)
  {
    // Button just pressed
    btnHoldStart = millis();
    btnWasPressed = true;
  }
  else if (!btnState && btnWasPressed)
  {
    // Button released
    unsigned long holdDuration = millis() - btnHoldStart;
    btnWasPressed = false;

    if (holdDuration > 500)
    {
      // Long press - cycle RGB effect
      rgbEffect = (rgbEffect + 1) % 3;
      Serial.print("RGB Effect: ");
      Serial.println(EFFECT_NAMES[rgbEffect]);
    }
    else
    {
      // Short press - cycle mode
      currentMode = (currentMode + 1) % 4;
      Serial.print("Mode: ");
      Serial.println(MODE_NAMES[currentMode]);

      // Update LED states based on mode
      if (currentMode == 0)
      { // OFF
        setWhiteBrightness(0);
        stripOff();
      }
      else if (currentMode == 1)
      { // WHITE only
        if (whiteBrightness == 0)
          whiteBrightness = 128;
        setWhiteBrightness(whiteBrightness);
        stripOff();
      }
      else if (currentMode == 2)
      { // RGB only
        setWhiteBrightness(0);
        if (rgbBrightness == 0)
          rgbBrightness = 255;
      }
      else if (currentMode == 3)
      { // BOTH
        if (whiteBrightness == 0)
          whiteBrightness = 128;
        if (rgbBrightness == 0)
          rgbBrightness = 255;
        setWhiteBrightness(whiteBrightness);
      }
    }
  }

  // Update RGB strip based on current effect
  if (currentMode == 2 || currentMode == 3)
  {
    if (rgbEffect == 0)
    { // Solid color
      fillStrip(COLORS[currentColorIdx]);
    }
    else if (rgbEffect == 1)
    { // Rainbow
      rainbowCycle();
    }
    else if (rgbEffect == 2)
    { // Breathing
      breathingEffect(COLORS[currentColorIdx]);
    }
  }

  delay(20); // ~50 FPS update rate
}
