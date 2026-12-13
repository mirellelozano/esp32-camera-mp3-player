// Display test: writes "Hello!" then cycles the round screen through red, green, blue, white and black
// this was my first test of the GC9A01 display, just to make sure the wiring and colors were right

#include <Arduino_GFX_Library.h> // round screen library

// Display pins (CS is tied to GND, so it's not defined)
#define TFT_SCK  41 // screen clock pin (SCL)
#define TFT_MOSI 42 // screen data pin (SDA)
#define TFT_DC   2 // screen data/command pin
#define TFT_RST  48 // screen reset pin

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, GFX_NOT_DEFINED, TFT_SCK, TFT_MOSI, GFX_NOT_DEFINED); // sets up how the screen talks
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0 /* rotation */, true /* IPS */); // my round screen

void setup() { // runs one time at startup
  Serial.begin(115200); // start the serial monitor
  delay(1000); // wait a sec
  Serial.println("Display test starting"); // tell me the test started

  if (!gfx->begin()) 
  { // try to start the screen
    Serial.println("gfx->begin() failed"); // say if it failed
  } // end of if
  gfx->fillScreen(RGB565_BLACK); // black screen
  gfx->setTextColor(RGB565_WHITE); // white text
  gfx->setTextSize(3); // big text
  gfx->setCursor(50, 110); // move to the middle of the screen
  gfx->println("Hello!"); // write hello
  delay(2000); // leave it up for 2 seconds
} // end of setup

void loop() { // runs over and over forever
  gfx->fillScreen(RGB565_RED);   delay(1000); // red for 1 second
  gfx->fillScreen(RGB565_GREEN); delay(1000); // green for 1 second
  gfx->fillScreen(RGB565_BLUE);  delay(1000); // blue for 1 second
  gfx->fillScreen(RGB565_WHITE); delay(1000); // white for 1 second
  gfx->fillScreen(RGB565_BLACK); delay(1000); // black for 1 second
} // end of loop