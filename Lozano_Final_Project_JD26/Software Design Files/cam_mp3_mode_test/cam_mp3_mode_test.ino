// Mode manager test: switches between camera and music screens and reacts to all 5 buttons
// no camera or audio code in here yet, just placeholder screens to test the buttons and state logic
// note: these ladder thresholds are from my first calibration (before i swapped the 10k resistor for 4.7k)

#include <Arduino_GFX_Library.h> // round screen library

// Display pins (CS tied to GND)
#define TFT_SCK  41 // screen clock pin (SCL)
#define TFT_MOSI 42 // screen data pin (SDA)
#define TFT_DC   2 // screen data/command pin
#define TFT_RST  48 // screen reset pin

// Buttons
#define LADDER_PIN  1   // play/pause, next, previous
#define SHUTTER_PIN 3   // camera button to GND
#define MODE_PIN    0   // mode button to GND (shares BOOT)

// Ladder thresholds in mV (from my first calibration)
#define TH_NONE_MAX  336 // below this = nothing pressed
#define TH_PREV_MAX  810 // below this = previous
#define TH_NEXT_MAX  1439 // below this = next, above = play/pause

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, GFX_NOT_DEFINED, TFT_SCK, TFT_MOSI, GFX_NOT_DEFINED); // sets up how the screen talks
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0, true); // my round screen

enum Mode { MODE_CAMERA, MODE_MUSIC }; // the two modes
Mode mode = MODE_CAMERA; // start in camera mode

// Ladder state: 0 none, 1 play/pause, 2 next, 3 previous
int ladderStable = 0, ladderRaw = 0, ladderCount = 0; // keeps track of the music buttons
unsigned long ladderLast = 0; // last time i checked the music buttons

// Direct button state
bool lastShutter = HIGH, lastMode = HIGH; // last state of the two direct buttons
unsigned long lastDirectPress = 0; // last time one of them was pressed

void drawScreen(const char *title, uint16_t bg, const char *line2) { // draws a simple screen with a title and a second line
  gfx->fillScreen(bg); // fill the background color
  gfx->setTextColor(RGB565_WHITE); // white text
  gfx->setTextSize(3); // big text for the title
  gfx->setCursor(50, 90); // move to where the title goes
  gfx->println(title); // write the title
  gfx->setTextSize(2); // medium text for the second line
  gfx->setCursor(50, 140); // move to where the second line goes
  gfx->println(line2); // write the second line
} // end of drawScreen

void showMode() { // shows the screen for the current mode
  if (mode == MODE_CAMERA) { // if i'm in camera mode
    drawScreen("CAMERA", gfx->color565(0, 0, 120), "ready"); // blue screen
  } else { // if i'm in music mode
    drawScreen("MUSIC", gfx->color565(0, 100, 0), "ready"); // green screen
  } // end of if/else
} // end of showMode

void showAction(const char *text) { // shows which button was pressed
  gfx->fillRect(30, 130, 180, 40, mode == MODE_CAMERA ? gfx->color565(0, 0, 120) : gfx->color565(0, 100, 0)); // erase the old text with the mode's color
  gfx->setTextColor(RGB565_WHITE); // white text
  gfx->setTextSize(2); // medium text
  gfx->setCursor(50, 140); // move to the second line spot
  gfx->println(text); // write the button name
} // end of showAction

int readLadder() { // figures out which music button is pressed
  long sum = 0; // adds up the readings
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(LADDER_PIN); // read 8 times
  int mv = sum / 8; // average of the readings
  if (mv < TH_NONE_MAX) return 0; // nothing pressed
  if (mv < TH_PREV_MAX) return 3; // previous
  if (mv < TH_NEXT_MAX) return 2; // next
  return 1; // play/pause
} // end of readLadder

void handleLadder() { // does something when a music button is pressed
  if (millis() - ladderLast < 20) return; // only check every 20 ms
  ladderLast = millis(); // remember this check time

  int raw = readLadder(); // read the buttons
  if (raw == ladderRaw) { // if it's the same as last time
    if (ladderCount < 5) ladderCount++; // count up how long it's steady
  } else { // if it changed
    ladderCount = 0; // start counting over
    ladderRaw = raw; // remember the new reading
  } // end of if/else

  if (ladderCount >= 3 && raw != ladderStable) { // if steady and it's a new press
    ladderStable = raw; // lock it in
    if (mode == MODE_MUSIC && raw != 0) { // only act in music mode when something is pressed
      if (raw == 1) { Serial.println("Music: play/pause"); showAction("play/pause"); } // play/pause button
      if (raw == 2) { Serial.println("Music: next");       showAction("next"); } // next button
      if (raw == 3) { Serial.println("Music: previous");   showAction("previous"); } // previous button
    } else if (mode == MODE_CAMERA && raw != 0) { // in camera mode these buttons do nothing
      Serial.println("(ladder ignored in camera mode)"); // just tell me it was ignored
    } // end of if/else
  } // end of if
} // end of handleLadder

void handleDirect() { // checks the camera + mode buttons
  bool s = digitalRead(SHUTTER_PIN); // read the camera button
  bool m = digitalRead(MODE_PIN); // read the mode button

  if (millis() - lastDirectPress > 300) { // wait 300 ms between presses
    if (m == LOW && lastMode == HIGH) { // mode button just pressed
      mode = (mode == MODE_CAMERA) ? MODE_MUSIC : MODE_CAMERA; // flip to the other mode
      Serial.println(mode == MODE_CAMERA ? "Mode: CAMERA" : "Mode: MUSIC"); // tell me which mode
      showMode(); // draw that mode's screen
      lastDirectPress = millis(); // remember the time
    } else if (s == LOW && lastShutter == HIGH) { // camera button just pressed
      if (mode == MODE_CAMERA) { // only counts in camera mode
        Serial.println("Camera: shutter"); // tell me
        showAction("shutter!"); // show it on the screen
      } else { // in music mode
        Serial.println("(shutter ignored in music mode)"); // just tell me it was ignored
      } // end of if/else
      lastDirectPress = millis(); // remember the time
    } // end of if/else
  } // end of if
  lastShutter = s; // remember camera button state
  lastMode = m; // remember mode button state
} // end of handleDirect

void setup() { // runs one time at startup
  Serial.begin(115200); // start the serial monitor
  delay(1000); // wait a sec

  analogReadResolution(12); // 12-bit button readings
  analogSetPinAttenuation(LADDER_PIN, ADC_11db); // lets it read up to about 3.3V
  pinMode(LADDER_PIN, INPUT); // music buttons pin is an input
  pinMode(SHUTTER_PIN, INPUT_PULLUP); // camera button input with pull-up
  pinMode(MODE_PIN, INPUT_PULLUP); // mode button input with pull-up

  gfx->begin(); // start the screen
  showMode(); // show the starting mode
  Serial.println("Mode manager ready: CAMERA"); // tell me it's ready
} // end of setup

void loop() { // runs over and over forever
  handleLadder(); // check the music buttons
  handleDirect(); // check the camera + mode buttons
} // end of loop
