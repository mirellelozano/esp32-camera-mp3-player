#include "esp_camera.h" // camera library
#include "img_converters.h" // turns a camera frame into a jpg
#include "FS.h" // file system stuff
#include "SD_MMC.h" // lets me use the sd card
#include "Audio.h" // mp3 player library
#include <Arduino_GFX_Library.h> // round screen library

// Orientation switches
#define FLIP_VERTICAL  0 // 1 = flip the picture upside down
#define MIRROR_HORIZ   1 // 1 = flip the picture left to right

#define CAM_ROT   1 // screen rotation in camera mode (use the number that worked for you)
#define MUSIC_ROT 3 // screen rotation in music mode (we'll tune this one)

#define SAVE_ROTATE_180 1 // 1 = turn saved photos 180 degrees (screen isn't affected)

// Display pins (CS tied to GND)
#define TFT_SCK  41 // screen clock pin (SCL)
#define TFT_MOSI 42 // screen data pin (SDA)
#define TFT_DC   2 // screen data/command pin
#define TFT_RST  48 // screen reset pin

// SD pins (1-bit SD_MMC)
#define SD_CLK 39 // sd card clock pin
#define SD_CMD 38 // sd card command pin
#define SD_D0  40 // sd card data pin

// Audio pins
#define I2S_BCLK 21 // amp bit clock pin
#define I2S_LRC  47 // amp left/right clock pin
#define I2S_DIN  14 // amp data pin
#define VOLUME   14 // how loud it is (0 to 21)

// Music screen look
#define RGB565(r,g,b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))  // makes a color from r, g, b

#define COL_BG      RGB565(255, 170, 205) // pink background
#define COL_TEXT    RGB565(120, 20, 80) // deep magenta text
#define COL_DISC    RGB565(35, 35, 45) // vinyl color
#define COL_GROOVE  RGB565(75, 75, 90) // grooves on the record
#define COL_MARK    RGB565(210, 210, 225) // spinning highlights
#define COL_LABEL   RGB565(255, 255, 255) // white label in the middle
#define COL_BAR_BG  RGB565(255, 228, 240) // empty part of the bar
#define COL_BAR_FG  RGB565(220, 30, 120) // filled part of the bar

#define REC_CX 120 // record center x
#define REC_CY 118 // record center y
#define REC_R  56 // record size (radius)
#define LABEL_R 24 // white label size
#define MARK_R  40 // how far out the spinning dots are

#define BAR_X 40 // progress bar left edge
#define BAR_Y 184 // progress bar top edge
#define BAR_W 160 // progress bar width
#define BAR_H 8 // progress bar height

int spinAngle = 0; // how far the record has spun
unsigned long lastUiTick = 0; // last time i updated the music screen
uint32_t lastCur = 0xFFFFFFFF, lastDur = 0xFFFFFFFF; // last song time/length i drew

// Buttons 
#define LADDER_PIN  1 // 3 music buttons share this pin
#define SHUTTER_PIN 3 // camera button (other side to GND)
#define MODE_PIN    0 // mode button (other side to GND)
#define TH_NONE_MAX  415 // below this = nothing pressed
#define TH_PREV_MAX  888 // below this = previous
#define TH_NEXT_MAX  1439 // below this = next, above = play/pause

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

#define MAX_TRACKS 60 // most songs it can hold

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, GFX_NOT_DEFINED, TFT_SCK, TFT_MOSI, GFX_NOT_DEFINED); // sets up how the screen talks
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 1, true); // my round screen
Audio audio; // my mp3 player

enum Mode { MODE_CAMERA, MODE_MUSIC }; // the two modes
Mode mode = MODE_CAMERA; // start in camera mode

bool sdOk = false; // is the sd card working
bool cameraOn = false; // is the camera running
bool paused = false; // is the music paused
bool modeToggleRequested = false; // did i press the mode button
bool shutterRequested = false; // did i press the camera button

String tracks[MAX_TRACKS]; // list of song file names
int trackCount = 0; // how many songs i found
int current = 0; // which song is playing

// Ladder state: 0 none, 1 play/pause, 2 next, 3 previous
int ladderStable = 0, ladderRaw = 0, ladderCount = 0; // keeps track of the music buttons
unsigned long ladderLast = 0; // last time i checked the music buttons

// Direct button state
bool lastShutter = HIGH, lastMode = HIGH; // last state of the two direct buttons
unsigned long lastDirectPress = 0; // last time one of them was pressed

// Camera  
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
  config.frame_size = FRAMESIZE_QVGA; // 320x240 picture size
  config.fb_count = 2; // use 2 frame buffers
  config.fb_location = CAMERA_FB_IN_PSRAM; // keep the frames in psram
  config.grab_mode = CAMERA_GRAB_LATEST; // always grab the newest frame

  esp_err_t err = esp_camera_init(&config); // try to start the camera
  if (err != ESP_OK) { // if it didn't work
    Serial.printf("Camera init failed: 0x%x\n", err); // print the error
    return false; // tell the code it failed
  } 
  return true; // camera started fine
} // end of initCamera

bool startCamera() { // starts camera + gets it ready
  if (!initCamera()) { // if the camera won't start
    gfx->fillScreen(RGB565_BLACK); // black screen
    gfx->setTextColor(RGB565_RED); // red text
    gfx->setTextSize(2); // medium text
    gfx->setCursor(40, 110); // move text to the middle
    gfx->println("Camera failed"); // tell me it failed
    cameraOn = false; // camera is off
    return false; // tell the code it failed
  }                                                
  sensor_t *s = esp_camera_sensor_get(); // get the camera sensor
  if (s) { // if i got it
    s->set_vflip(s, FLIP_VERTICAL); // flip upside down if needed
    s->set_hmirror(s, MIRROR_HORIZ); // mirror if needed
  }                                                
  for (int i = 0; i < 3; i++) { // do this 3 times
    camera_fb_t *tmp = esp_camera_fb_get(); // grab a frame
    if (tmp) esp_camera_fb_return(tmp); // throw it away
    delay(50); // wait a little
  }                                                
  cameraOn = true; // camera is on now
  Serial.println("Camera started"); // tell me it started
  return true; // all good
} // end of startCamera

void stopCamera() { // turns the camera off
  if (cameraOn) { // only if it's on
    esp_camera_deinit(); // shut it down to free memory
    cameraOn = false; // camera is off now
    Serial.println("Camera stopped"); // tell me it stopped
  }                                               
} // end of stopCamera

void savePhoto(camera_fb_t *fb) { // saves a picture to the sd card
  if (!sdOk) { // if there's no sd card
    Serial.println("No SD card, can't save"); // say so
    return; // quit
  }
  camera_fb_t rot = *fb; // copy of the frame info
  uint16_t *flipped = nullptr; // space for the turned picture
#if SAVE_ROTATE_180
  size_t n = (size_t)fb->width * fb->height; // how many pixels
  flipped = (uint16_t *)ps_malloc(n * 2); // get memory from psram
  if (flipped) { // if i got it
    uint16_t *src = (uint16_t *)fb->buf; // the original pixels
    for (size_t i = 0; i < n; i++) flipped[i] = src[n - 1 - i]; // copy them backwards
    rot.buf = (uint8_t *)flipped; // use the turned copy
  } // end of if
#endif
  uint8_t *jpg = nullptr; // where the jpg will go
  size_t jpgLen = 0; // how big the jpg is
  if (!frame2jpg(&rot, 90, &jpg, &jpgLen)) { // turn the frame into a jpg (quality 90)
    Serial.println("JPEG conversion failed"); // say if it failed
    if (flipped) free(flipped); // free the memory
    return; // quit
  }
  String path = "/photos/img_" + String(millis()) + ".jpg"; // file name uses the time
  File f = SD_MMC.open(path, FILE_WRITE); // make the file
  if (!f) { // if it won't open
    Serial.println("Could not open file for writing");
  } else { // otherwise
    f.write(jpg, jpgLen); // write the picture
    f.close(); // close the file
    Serial.printf("Saved %s (%u bytes)\n", path.c_str(), (unsigned)jpgLen); // tell me it saved
  } // end of if/else
  free(jpg); // free the jpg memory
  if (flipped) free(flipped); // free the turned copy
} // end of savePhoto

void cameraLoop() { // runs over and over in camera mode
  if (!cameraOn) return; // do nothing if camera is off
  camera_fb_t *fb = esp_camera_fb_get(); // grab a new frame
  if (!fb) return; // skip if it didn't work

  if (shutterRequested) { // if i pressed the camera button
    shutterRequested = false; // reset the button flag
    savePhoto(fb); // save the picture
    gfx->fillScreen(RGB565_WHITE); // flash the screen white
    delay(150); // hold the flash a sec
  }                                              

  // Draw the center 240x240 crop of the 320x240 frame
  const int srcW = 320; // frame width
  const int cropX = 40; // cut 40 pixels off the left side
  for (int y = 0; y < 240; y++) { // go through each row
    uint16_t *row = (uint16_t *)fb->buf + (y * srcW + cropX); // find the start of this row
    gfx->draw16bitBeRGBBitmap(0, y, row, 240, 1); // draw the row on the screen
  }                                                
  esp_camera_fb_return(fb); // give the frame back
} // end of cameraLoop

// Music 
void sortTracks() { // puts songs in order by name
  for (int i = 0; i < trackCount - 1; i++) { // go through each song
    for (int j = i + 1; j < trackCount; j++) { // compare to the songs after it
      String a = tracks[i]; a.toLowerCase(); // first name in lowercase
      String b = tracks[j]; b.toLowerCase(); // second name in lowercase
      if (a > b) { // if they're in the wrong order
        String tmp = tracks[i]; // save the first one
        tracks[i] = tracks[j]; // put the second one first
        tracks[j] = tmp; // put the first one second
      }                                         
    }                                           
  }                                               
} // end of sortTracks

void loadTracks() { // finds the mp3s on the sd card
  File dir = SD_MMC.open("/music"); // open the music folder
  if (!dir || !dir.isDirectory()) { // if there's no music folder
    Serial.println("No /music folder found");     
    return; // quit
  }                                               
  File f = dir.openNextFile(); // get the first file
  while (f && trackCount < MAX_TRACKS) { // keep going while there are files
    String name = f.name(); // get the file name
    String lower = name; // copy the name
    lower.toLowerCase(); // make the copy lowercase
    if (!f.isDirectory() && lower.endsWith(".mp3") && !name.startsWith(".")) { // only real mp3 files
      tracks[trackCount++] = "/music/" + name; // add it to my list
      Serial.println("Found: " + tracks[trackCount - 1]); // print what i found
    }                                              
    f = dir.openNextFile(); // go to the next file
  }
  sortTracks(); // put the songs in order
} // end of loadTracks

String trackLabel() { // makes the song name for the screen
  String n = tracks[current]; // get the current song path
  n.remove(0, 7); // cut off "/music/"
  if (n.length() > 4) n.remove(n.length() - 4); // cut off ".mp3"
  int i = 0; // where the real title starts
  if (n.length() > 1 && isAlpha(n[0]) && isDigit(n[1])) i = 1; // skip the album letter
  int j = i; // look for the track number
  while (j < (int)n.length() && isDigit(n[j])) j++; // skip the digits
  if (j > i && j < (int)n.length()) { // if there was a track number
    while (j < (int)n.length() && (n[j] == ' ' || n[j] == '_' || n[j] == '-' || n[j] == '.')) j++; // skip spaces/dashes after it
    n.remove(0, j); // cut off the prefix
  } // end of if
  if (n.length() > 28) n = n.substring(0, 28); // keep only 28 letters so it fits
  return n; // give back the name
} // end of trackLabel

void drawMarkers(uint16_t color) { // draws the 2 spinning dots
  for (int k = 0; k < 2; k++) { // do it for each dot
    float a = (spinAngle + k * 180) * 0.0174533f; // angle in radians (2nd dot is opposite)
    int x = REC_CX + (int)(cosf(a) * MARK_R); // dot x spot
    int y = REC_CY + (int)(sinf(a) * MARK_R); // dot y spot
    gfx->fillCircle(x, y, 4, color); // draw the dot
  }
} // end of drawMarkers

void drawLabelIcon() { // draws the white center + play/pause
  gfx->fillCircle(REC_CX, REC_CY, LABEL_R, COL_LABEL); // white circle in the middle
  if (paused) { // if the music is paused
    gfx->fillRect(REC_CX - 9, REC_CY - 10, 6, 20, COL_TEXT); // left pause bar
    gfx->fillRect(REC_CX + 3, REC_CY - 10, 6, 20, COL_TEXT); // right pause bar
  } else { // if it's playing
    gfx->fillTriangle(REC_CX - 6, REC_CY - 10, REC_CX - 6, REC_CY + 10,
                      REC_CX + 10, REC_CY, COL_TEXT); // play triangle
  }                                               
} // end of drawLabelIcon

void drawProgress(uint32_t cur, uint32_t dur) { // draws the bar + time
  int fill = 0; // how much of the bar is filled
  if (dur > 0) { // if i know how long the song is
    if (cur > dur) cur = dur; // don't go past the end
    fill = (int)((uint64_t)BAR_W * cur / dur); // figure out the filled width
  }                                                
  gfx->fillRect(BAR_X, BAR_Y, BAR_W, BAR_H, COL_BAR_BG); // draw the empty bar
  if (fill > 0) gfx->fillRect(BAR_X, BAR_Y, fill, BAR_H, COL_BAR_FG); // draw the filled part
  gfx->drawRect(BAR_X, BAR_Y, BAR_W, BAR_H, COL_TEXT); // outline around the bar

  char buf[24]; // space for the time text
  if (dur > 0) { // if i know the song length
    snprintf(buf, sizeof(buf), "%u:%02u/%u:%02u", // make text like 1:23/3:45
             (unsigned)(cur / 60), (unsigned)(cur % 60), // current minutes and seconds
             (unsigned)(dur / 60), (unsigned)(dur % 60)); // total minutes and seconds
  } else { // if i don't know the length
    snprintf(buf, sizeof(buf), "%u:%02u/--:--", // make text like 1:23/--:--
             (unsigned)(cur / 60), (unsigned)(cur % 60)); // current minutes and seconds
  }                                              
  gfx->fillRect(40, 200, 160, 16, COL_BG); // erase the old time text
  gfx->setTextColor(COL_TEXT); // magenta text
  gfx->setTextSize(2); // medium text
  gfx->setCursor(120 - strlen(buf) * 6, 200); // center the text
  gfx->print(buf); // write the time
} // end of drawProgress

void drawMusicScreen() { // draws the whole music screen
  gfx->fillScreen(COL_BG); // pink background
  gfx->setTextColor(COL_TEXT); // magenta text
  gfx->setTextSize(2); // medium text

  if (trackCount == 0) { // if there are no songs
    gfx->setCursor(42, 110); // move to the middle
    gfx->print("No MP3s found"); // say there's nothing
    return; // quit
  }                                              

  String cnt = String(current + 1) + "/" + String(trackCount); // text like 2/5
  gfx->setCursor(120 - cnt.length() * 6, 16); // center it at the top
  gfx->print(cnt); // write the song number

  String t = trackLabel(); // get the song name
  if (t.length() <= 13) { // short names get bigger text
    gfx->setTextSize(2); // medium text
    gfx->setCursor(120 - t.length() * 6, 40); // center it
  } else { // long names get smaller text
    gfx->setTextSize(1); // small text
    gfx->setCursor(120 - t.length() * 3, 44); // center it
  } // end of if/else
  gfx->print(t); // write the song name

  // record, grooves, label, highlights
  gfx->fillCircle(REC_CX, REC_CY, REC_R, COL_DISC); // black record
  gfx->drawCircle(REC_CX, REC_CY, 34, COL_GROOVE); // inner groove
  gfx->drawCircle(REC_CX, REC_CY, 47, COL_GROOVE); // middle groove
  gfx->drawCircle(REC_CX, REC_CY, 52, COL_GROOVE); // outer groove
  drawLabelIcon(); // white center + play/pause
  drawMarkers(COL_MARK); // spinning dots

  lastCur = lastDur = 0xFFFFFFFF; // make the next tick redraw the bar
  drawProgress(0, 0); // draw an empty bar
} // end of drawMusicScreen

// Called often from loop(): spins the record and updates the bar
void updateMusicUI() { // keeps the music screen moving
  if (mode != MODE_MUSIC || trackCount == 0) return; // only in music mode with songs
  if (millis() - lastUiTick < 100) return; // only update every 0.1 sec
  lastUiTick = millis(); // remember this update time

  if (!paused) { // only spin if it's playing
    drawMarkers(COL_DISC); // erase old dots
    spinAngle = (spinAngle + 15) % 360; // spin a little more
    drawMarkers(COL_MARK); // draw new dots
  }                                               

  uint32_t cur = audio.getAudioCurrentTime(); // how far into the song
  uint32_t dur = audio.getAudioFileDuration(); // how long the song is
  if (cur != lastCur || dur != lastDur) { // only redraw if it changed
    lastCur = cur; // remember the time
    lastDur = dur; // remember the length
    drawProgress(cur, dur); // update the bar
  }                                               
} // end of updateMusicUI

void playCurrent() { // plays the current song
  if (trackCount == 0) return; // quit if no songs
  Serial.println("Playing: " + tracks[current]); // print which song
  paused = false; // not paused anymore
  audio.connecttoFS(SD_MMC, tracks[current].c_str()); // start the song from the sd card
  drawMusicScreen(); // redraw the music screen
} // end of playCurrent

// Mode switching 
void switchMode() { // switches camera <-> music
  if (mode == MODE_CAMERA) { // if i'm in camera mode
    stopCamera(); // turn the camera off
    mode = MODE_MUSIC; // go to music mode
    gfx->setRotation(MUSIC_ROT); // music screen rotation
    Serial.println("Mode: MUSIC"); // tell me
    if (trackCount > 0) playCurrent(); // play a song if there is one
    else drawMusicScreen(); // otherwise just show the screen
  } else { // if i'm in music mode
    audio.stopSong(); // stop the music
    mode = MODE_CAMERA; // go to camera mode
    Serial.println("Mode: CAMERA"); 
    gfx->setRotation(CAM_ROT); // camera screen rotation
    gfx->fillScreen(RGB565_BLACK); // clear the screen
    startCamera(); // turn the camera back on
  }                                               
} // end of switchMode

// Buttons 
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
  }                                             

  if (ladderCount >= 3 && raw != ladderStable) { // if steady and it's a new press
    ladderStable = raw; // lock it in
    if (mode != MODE_MUSIC || raw == 0 || trackCount == 0) return; // ignore if not music mode, no press, or no songs

    if (raw == 1) { // play/pause button
      audio.pauseResume(); // pause or resume the song
      paused = !paused; // flip the paused flag
      Serial.println("Music: play/pause"); 
      drawMusicScreen(); // redraw the screen
    } else if (raw == 2) { // next button
      current = (current + 1) % trackCount; // go to the next song (wraps around)
      Serial.println("Music: next");             
      playCurrent(); // play it
    } else if (raw == 3) { // previous button
      current = (current - 1 + trackCount) % trackCount; // go back a song (wraps around)
      Serial.println("Music: previous");         
      playCurrent(); // play it
    }                                          
  }                                               
} // end of handleLadder

void handleDirect() { // checks the camera + mode buttons
  bool s = digitalRead(SHUTTER_PIN); // read the camera button
  bool m = digitalRead(MODE_PIN); // read the mode button

  if (millis() - lastDirectPress > 300) { // wait 300 ms between presses
    if (m == LOW && lastMode == HIGH) { // mode button just pressed
      modeToggleRequested = true; // ask to switch modes
      lastDirectPress = millis(); // remember the time
    } else if (s == LOW && lastShutter == HIGH) { // camera button just pressed
      if (mode == MODE_CAMERA) shutterRequested = true; // only take a pic in camera mode
      lastDirectPress = millis(); // remember the time
    }                                              
  }                                               
  lastShutter = s; // remember camera button state
  lastMode = m; // remember mode button state
} // end of handleDirect

// Called by the audio library when a song ends
void audio_eof_mp3(const char *info) { // runs when a song finishes
  if (mode == MODE_MUSIC && trackCount > 0) { // only in music mode with songs
    Serial.println("Finished song");              
    current = (current + 1) % trackCount; // go to the next song
    playCurrent(); // play it
  }                                                
} // end of audio_eof_mp3

// Setup / loop 
void setup() { // runs one time at startup
  Serial.begin(115200); // start the serial monitor
  delay(1000); // wait a sec

  analogReadResolution(12); // 12-bit button readings
  analogSetPinAttenuation(LADDER_PIN, ADC_11db); // lets it read up to about 3.3V
  pinMode(LADDER_PIN, INPUT); // music buttons pin is an input
  pinMode(SHUTTER_PIN, INPUT_PULLUP); // camera button input with pull-up
  pinMode(MODE_PIN, INPUT_PULLUP); // mode button input with pull-up

  gfx->begin(); // start the screen
  gfx->setRotation(CAM_ROT); // camera screen rotation
  gfx->fillScreen(RGB565_BLACK); // black screen

  SD_MMC.setPins(SD_CLK, SD_CMD, SD_D0); // tell it which sd pins i'm using
  for (int i = 0; i < 3 && !sdOk; i++) { // try up to 3 times
    sdOk = SD_MMC.begin("/sdcard", true, false, SDMMC_FREQ_DEFAULT); // try to mount the card
    if (!sdOk) { SD_MMC.end(); delay(300); } // if it fails, reset and wait
  }                                               
  Serial.println(sdOk ? "SD ready" : "SD mount failed");   
  if (sdOk) { // if the card works
    if (!SD_MMC.exists("/photos")) SD_MMC.mkdir("/photos"); // make the photos folder if it's missing
    loadTracks(); // find the songs
  }                                                

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DIN); // tell the audio library my amp pins
  audio.setVolume(VOLUME); // set the volume

  startCamera(); // start in camera mode
  Serial.println("Ready: CAMERA mode");            
} // end of setup

void loop() { // runs over and over forever
  handleLadder(); // check the music buttons
  handleDirect(); // check the camera + mode buttons

  if (modeToggleRequested) { // if i pressed the mode button
    modeToggleRequested = false; // reset the flag
    switchMode(); // switch modes
  }                                                

  if (mode == MODE_CAMERA) cameraLoop(); // camera mode: show the preview
  else { audio.loop(); updateMusicUI(); } // music mode: keep the music going + update the screen
} // end of loop
