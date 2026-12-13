// Preview + shutter test: shows the live camera on the round screen and saves a jpg to the sd card when i press the button
// this is before the music mode was added, and it doesn't rotate the saved photo (the final sketch does)
// shutter was the BOOT button at first (GPIO 0) but pressing it shook the camera, so it's an external button on GPIO 1 now

#include "esp_camera.h" // camera library
#include "img_converters.h" // turns a camera frame into a jpg
#include "FS.h" // file system stuff
#include "SD_MMC.h" // lets me use the sd card
#include <Arduino_GFX_Library.h> // round screen library

// ---- Orientation switches ----
#define FLIP_VERTICAL  1 // 1 = flip the picture upside down
#define MIRROR_HORIZ   1 // 1 = flip the picture left to right

// Shutter button on GPIO 1 (active low, other side to GND)
#define SHUTTER_PIN 1 // camera button pin

// Display pins (CS tied to GND)
#define TFT_SCK  41 // screen clock pin (SCL)
#define TFT_MOSI 42 // screen data pin (SDA)
#define TFT_DC   2 // screen data/command pin
#define TFT_RST  48 // screen reset pin

// SD pins (1-bit SD_MMC)
#define SD_CLK 39 // sd card clock pin
#define SD_CMD 38 // sd card command pin
#define SD_D0  40 // sd card data pin

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, GFX_NOT_DEFINED, TFT_SCK, TFT_MOSI, GFX_NOT_DEFINED); // sets up how the screen talks
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0, true); // my round screen

// Camera pins
#define PWDN_GPIO_NUM  -1 // not used
#define RESET_GPIO_NUM -1 // not used
#define XCLK_GPIO_NUM  15 // camera clock
#define SIOD_GPIO_NUM  4 // camera control data
#define SIOC_GPIO_NUM  5 // camera control clock
#define Y9_GPIO_NUM    16 // camera data pin
#define Y8_GPIO_NUM    17 // camera data pin
#define Y7_GPIO_NUM    18 // camera data pin
#define Y6_GPIO_NUM    12 // camera data pin
#define Y5_GPIO_NUM    10 // camera data pin
#define Y4_GPIO_NUM    8 // camera data pin
#define Y3_GPIO_NUM    9 // camera data pin
#define Y2_GPIO_NUM    11 // camera data pin
#define VSYNC_GPIO_NUM 6 // camera frame sync
#define HREF_GPIO_NUM  7 // camera line sync
#define PCLK_GPIO_NUM  13 // camera pixel clock

bool sdOk = false; // is the sd card working
unsigned long lastShot = 0; // last time i took a photo

bool initCamera() { // sets up the camera
  camera_config_t config = {}; // empty camera settings
  config.ledc_channel = LEDC_CHANNEL_0; // channel for the camera clock
  config.ledc_timer   = LEDC_TIMER_0; // timer for the camera clock
  config.pin_d0 = Y2_GPIO_NUM;  config.pin_d1 = Y3_GPIO_NUM; // data pins 0 and 1
  config.pin_d2 = Y4_GPIO_NUM;  config.pin_d3 = Y5_GPIO_NUM; // data pins 2 and 3
  config.pin_d4 = Y6_GPIO_NUM;  config.pin_d5 = Y7_GPIO_NUM; // data pins 4 and 5
  config.pin_d6 = Y8_GPIO_NUM;  config.pin_d7 = Y9_GPIO_NUM; // data pins 6 and 7
  config.pin_xclk = XCLK_GPIO_NUM; // clock pin
  config.pin_pclk = PCLK_GPIO_NUM; // pixel clock pin
  config.pin_vsync = VSYNC_GPIO_NUM; // frame sync pin
  config.pin_href = HREF_GPIO_NUM; // line sync pin
  config.pin_sccb_sda = SIOD_GPIO_NUM; // control data pin
  config.pin_sccb_scl = SIOC_GPIO_NUM; // control clock pin
  config.pin_pwdn = PWDN_GPIO_NUM; // power down pin (not used)
  config.pin_reset = RESET_GPIO_NUM; // reset pin (not used)
  config.xclk_freq_hz = 20000000; // camera clock speed
  config.pixel_format = PIXFORMAT_RGB565; // raw color pixels for the screen
  config.frame_size = FRAMESIZE_QVGA;      // 320x240
  config.fb_count = 2; // use 2 frame buffers
  config.fb_location = CAMERA_FB_IN_PSRAM; // keep the frames in psram
  config.grab_mode = CAMERA_GRAB_LATEST; // always grab the newest frame

  esp_err_t err = esp_camera_init(&config); // try to start the camera
  if (err != ESP_OK) { // if it didn't work
    Serial.printf("Camera init failed: 0x%x\n", err); // print the error
    return false; // tell the code it failed
  } // end of if
  return true; // camera started fine
} // end of initCamera

void savePhoto(camera_fb_t *fb) { // saves a picture to the sd card
  if (!sdOk) { // if there's no sd card
    Serial.println("No SD card, can't save"); // say so
    return; // quit
  } // end of if
  uint8_t *jpg = nullptr; // where the jpg will go
  size_t jpgLen = 0; // how big the jpg is
  if (!frame2jpg(fb, 90, &jpg, &jpgLen)) { // turn the frame into a jpg (quality 90)
    Serial.println("JPEG conversion failed"); // say if it failed
    return; // quit
  } // end of if
  String path = "/photos/img_" + String(millis()) + ".jpg"; // file name uses the time
  File f = SD_MMC.open(path, FILE_WRITE); // make the file
  if (!f) { // if it won't open
    Serial.println("Could not open file for writing"); // say so
  } else { // otherwise
    f.write(jpg, jpgLen); // write the picture
    f.close(); // close the file
    Serial.printf("Saved %s (%u bytes)\n", path.c_str(), (unsigned)jpgLen); // tell me it saved
  } // end of if/else
  free(jpg); // free the memory
} // end of savePhoto

void setup() { // runs one time at startup
  Serial.begin(115200); // start the serial monitor
  delay(1000); // wait a sec
  pinMode(SHUTTER_PIN, INPUT_PULLUP); // camera button input with pull-up

  gfx->begin(); // start the screen
  gfx->fillScreen(RGB565_BLACK); // black screen

  if (!initCamera()) { // if the camera won't start
    gfx->setTextColor(RGB565_RED); // red text
    gfx->setTextSize(2); // medium text
    gfx->setCursor(40, 110); // move text to the middle
    gfx->println("Camera failed"); // tell me it failed
    return; // stop here
  } // end of if
  sensor_t *s = esp_camera_sensor_get(); // get the camera sensor
  if (s) { // if i got it
    s->set_vflip(s, FLIP_VERTICAL); // flip upside down if needed
    s->set_hmirror(s, MIRROR_HORIZ); // mirror if needed
  } // end of if

  SD_MMC.setPins(SD_CLK, SD_CMD, SD_D0); // tell it which sd pins i'm using
  for (int i = 1; i <= 3 && !sdOk; i++) { // try up to 3 times
    sdOk = SD_MMC.begin("/sdcard", true, false, SDMMC_FREQ_DEFAULT); // try to mount the card
    if (!sdOk) { SD_MMC.end(); delay(300); } // if it fails, reset and wait
  } // end of for
  if (sdOk && !SD_MMC.exists("/photos")) SD_MMC.mkdir("/photos"); // make the photos folder if it's missing
  Serial.println(sdOk ? "SD ready" : "SD mount failed"); // tell me if the card works
  Serial.println("Preview running. Press BUTTON to take a photo."); // tell me it's ready
} // end of setup

void loop() { // runs over and over forever
  camera_fb_t *fb = esp_camera_fb_get(); // grab a new frame
  if (!fb) return; // skip if it didn't work

  // Shutter pressed? (with 1 second lockout between shots)
  if (digitalRead(SHUTTER_PIN) == LOW && millis() - lastShot > 1000) { // button pressed and it's been a second
    lastShot = millis(); // remember the time
    esp_camera_fb_return(fb);      // release the old frame
    delay(400);                    // let the board stop shaking
    fb = esp_camera_fb_get();      // grab a fresh frame
    if (!fb) return; // skip if it didn't work
    savePhoto(fb); // save the picture
    gfx->fillScreen(RGB565_WHITE); // flash so you know it fired
    delay(150); // hold the flash a sec
  } // end of if

  // Draw center 240x240 crop of the 320x240 frame
  const int srcW = 320; // frame width
  const int cropX = 40; // cut 40 pixels off the left side
  for (int y = 0; y < 240; y++) { // go through each row
    uint16_t *row = (uint16_t *)fb->buf + (y * srcW + cropX); // find the start of this row
    gfx->draw16bitBeRGBBitmap(0, y, row, 240, 1); // draw the row on the screen
  } // end of for
  esp_camera_fb_return(fb); // give the frame back
} // end of loop
