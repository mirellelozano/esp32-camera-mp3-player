// Music + ladder test: plays mp3s from /music and controls them with the 3 resistor ladder buttons
// play/pause, next and previous all share GPIO 1 (this was before the camera and the mode button got added)
// note: these thresholds are from my first calibration (before i swapped the 10k resistor for 4.7k)

#include "Audio.h" // mp3 player library
#include "FS.h" // file system stuff
#include "SD_MMC.h" // lets me use the sd card

// I2S pins to the MAX98357A
#define I2S_BCLK 21 // amp bit clock pin
#define I2S_LRC  47 // amp left/right clock pin
#define I2S_DIN  14 // amp data pin

// SD pins (1-bit SD_MMC)
#define SD_CLK 39 // sd card clock pin
#define SD_CMD 38 // sd card command pin
#define SD_D0  40 // sd card data pin

// Button ladder
#define LADDER_PIN 1 // 3 music buttons share this pin
#define TH_NONE_MAX  336    // below this: nothing pressed
#define TH_PREV_MAX  810    // 336-810: previous
#define TH_NEXT_MAX  1439   // 810-1439: next, above: play/pause

#define MAX_TRACKS 20 // most songs it can hold
#define VOLUME 12 // how loud it is (0 to 21)

Audio audio; // my mp3 player
String tracks[MAX_TRACKS]; // list of song file names
int trackCount = 0; // how many songs i found
int current = 0; // which song is playing

// 0 = none, 1 = play/pause, 2 = next, 3 = previous
int lastStable = 0, lastRaw = 0, stableCount = 0; // keeps track of the music buttons
unsigned long lastRead = 0; // last time i checked the buttons

void loadTracks() { // finds the mp3s on the sd card
  File dir = SD_MMC.open("/music"); // open the music folder
  if (!dir || !dir.isDirectory()) { // if there's no music folder
    Serial.println("No /music folder found"); // say so
    return; // quit
  } // end of if
  File f = dir.openNextFile(); // get the first file
  while (f && trackCount < MAX_TRACKS) { // keep going while there are files
    String name = f.name(); // get the file name
    String lower = name; // copy the name
    lower.toLowerCase(); // make the copy lowercase
    if (!f.isDirectory() && lower.endsWith(".mp3") && !name.startsWith(".")) { // only real mp3 files
      tracks[trackCount++] = "/music/" + name; // add it to my list
      Serial.println("Found: " + tracks[trackCount - 1]); // print what i found
    } // end of if
    f = dir.openNextFile(); // go to the next file
  } // end of while
} // end of loadTracks

void playCurrent() { // plays the current song
  Serial.println("Playing: " + tracks[current]); // print which song
  audio.connecttoFS(SD_MMC, tracks[current].c_str()); // start the song from the sd card
} // end of playCurrent

int readLadder() { // figures out which music button is pressed
  long sum = 0; // adds up the readings
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(LADDER_PIN); // read 8 times
  int mv = sum / 8; // average of the readings
  if (mv < TH_NONE_MAX) return 0; // nothing pressed
  if (mv < TH_PREV_MAX) return 3;   // previous
  if (mv < TH_NEXT_MAX) return 2;   // next
  return 1;                         // play/pause
} // end of readLadder

void handleButtons() { // does something when a music button is pressed
  if (millis() - lastRead < 20) return;   // check every 20 ms
  lastRead = millis(); // remember this check time

  int raw = readLadder(); // read the buttons
  if (raw == lastRaw) { // if it's the same as last time
    if (stableCount < 5) stableCount++; // count up how long it's steady
  } else { // if it changed
    stableCount = 0; // start counting over
    lastRaw = raw; // remember the new reading
  } // end of if/else

  // Accept a change once the reading has been steady for 3 checks
  if (stableCount >= 3 && raw != lastStable) { // if steady and it's a new press
    lastStable = raw; // lock it in
    if (raw == 1) { // play/pause button
      audio.pauseResume(); // pause or resume the song
      Serial.println("Button: play/pause"); // tell me
    } else if (raw == 2) { // next button
      current = (current + 1) % trackCount; // go to the next song (wraps around)
      Serial.println("Button: next"); // tell me
      playCurrent(); // play it
    } else if (raw == 3) { // previous button
      current = (current - 1 + trackCount) % trackCount; // go back a song (wraps around)
      Serial.println("Button: previous"); // tell me
      playCurrent(); // play it
    } // end of if/else
  } // end of if
} // end of handleButtons

void setup() { // runs one time at startup
  Serial.begin(115200); // start the serial monitor
  delay(1000); // wait a sec

  analogReadResolution(12); // 12-bit button readings
  analogSetPinAttenuation(LADDER_PIN, ADC_11db); // lets it read up to about 3.3V
  pinMode(LADDER_PIN, INPUT); // music buttons pin is an input

  SD_MMC.setPins(SD_CLK, SD_CMD, SD_D0); // tell it which sd pins i'm using
  bool ok = false; // is the card working yet
  for (int i = 0; i < 3 && !ok; i++) { // try up to 3 times
    ok = SD_MMC.begin("/sdcard", true, false, SDMMC_FREQ_DEFAULT); // try to mount the card
    if (!ok) { SD_MMC.end(); delay(300); } // if it fails, reset and wait
  } // end of for
  if (!ok) { // if all 3 tries failed
    Serial.println("SD mount failed"); // say so
    return; // stop here
  } // end of if

  loadTracks(); // find the songs
  if (trackCount == 0) { // if there are none
    Serial.println("No MP3 files found"); // say so
    return; // stop here
  } // end of if

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DIN); // tell the audio library my amp pins
  audio.setVolume(VOLUME); // set the volume
  playCurrent(); // start the first song
} // end of setup

void loop() { // runs over and over forever
  audio.loop(); // keep the music going
  if (trackCount > 0) handleButtons(); // check the buttons if there are songs
} // end of loop

void audio_eof_mp3(const char *info) { // runs when a song finishes
  Serial.println("Finished song"); // tell me
  current = (current + 1) % trackCount; // go to the next song
  playCurrent(); // play it
} // end of audio_eof_mp3