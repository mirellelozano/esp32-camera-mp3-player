// Capture test (my milestone): takes one JPEG photo at startup and saves it to /photos on the sd card
// this one asks the camera for JPEG directly at 800x600, the final sketch saves 320x240 frames from RGB565 instead

#include "esp_camera.h" // camera library
#include "FS.h" // file system stuff
#include "SD_MMC.h" // lets me use the sd card

// ---- Orientation switches: 1 = on, 0 = off ----
#define FLIP_VERTICAL    1 // 1 = flip the picture upside down
#define MIRROR_HORIZ     1 // 1 = flip the picture left to right

// Camera pins (ESP32-S3 CAM board, same as ESP32-S3-EYE layout)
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

// SD card pins (1-bit SD_MMC)
#define SD_CLK 39 // sd card clock pin
#define SD_CMD 38 // sd card command pin
#define SD_D0  40 // sd card data pin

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
  config.pixel_format = PIXFORMAT_JPEG; // camera gives me a jpg directly
  config.frame_size = FRAMESIZE_SVGA; // 800x600, raise later
  config.jpeg_quality = 12; // lower number = better quality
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

void setup() { // runs one time at startup (the whole test happens here)
  Serial.begin(115200); // start the serial monitor
  delay(2000); // wait so i can open the monitor

  if (!initCamera()) return; // stop here if the camera won't start

  // Apply orientation after init
  sensor_t *s = esp_camera_sensor_get(); // get the camera sensor
  if (s) { // if i got it
    s->set_vflip(s, FLIP_VERTICAL); // flip upside down if needed
    s->set_hmirror(s, MIRROR_HORIZ); // mirror if needed
    Serial.printf("Orientation: vflip=%d hmirror=%d\n", FLIP_VERTICAL, MIRROR_HORIZ); // print the settings
  } // end of if

  SD_MMC.setPins(SD_CLK, SD_CMD, SD_D0); // tell it which sd pins i'm using
  bool sdOk = false; // is the card working yet
  for (int attempt = 1; attempt <= 3 && !sdOk; attempt++) { // try up to 3 times
    // 1-bit mode, don't format, slower 20 MHz clock
    sdOk = SD_MMC.begin("/sdcard", true, false, SDMMC_FREQ_DEFAULT); // try to mount the card
    if (!sdOk) { // if it didn't work
      Serial.printf("SD mount attempt %d failed\n", attempt); // say which try failed
      SD_MMC.end(); // reset the sd driver
      delay(500); // wait before trying again
    } // end of if
  } // end of for
  if (!sdOk) { // if all 3 tries failed
    Serial.println("SD mount failed"); // say so
    return; // stop here
  } // end of if

  if (!SD_MMC.exists("/photos")) SD_MMC.mkdir("/photos"); // make the photos folder if it's missing

  // Throw away a few frames so the new orientation and auto exposure settle
  for (int i = 0; i < 8; i++) { // do this 8 times
    camera_fb_t *tmp = esp_camera_fb_get(); // grab a frame
    if (tmp) esp_camera_fb_return(tmp); // throw it away
    delay(100); // wait a little
  } // end of for

  camera_fb_t *fb = esp_camera_fb_get(); // grab the real frame (already a jpg)
  if (!fb) { // if the capture failed
    Serial.println("Capture failed"); // say so
    return; // stop here
  } // end of if

  String path = "/photos/img_" + String(millis()) + ".jpg"; // file name uses the time
  File f = SD_MMC.open(path, FILE_WRITE); // make the file
  if (!f) { // if it won't open
    Serial.println("Could not open file for writing"); // say so
  } else { // otherwise
    f.write(fb->buf, fb->len); // write the picture to the card
    f.close(); // close the file
    Serial.printf("Saved %s (%u bytes)\n", path.c_str(), fb->len); // tell me it saved
  } // end of if/else
  esp_camera_fb_return(fb); // give the frame back
} // end of setup

void loop() {} // nothing to do here, the photo is taken in setup
