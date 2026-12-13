// Music test: plays mp3s from /music on the sd card and uses two simple buttons to test the controls
// BOOT button = play/pause, button on GPIO 1 = next song (this was before i built the resistor ladder)
// needs the 16M Flash partition scheme or the sketch is too big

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

// Test buttons (active low)
#define BTN_PLAY 0   // BOOT button: play/pause (don't hold at power-up)
#define BTN_NEXT 1   // my button: next track

#define MAX_TRACKS 20 // most songs it can hold
#define VOLUME 12 // how loud it is (0 to 21)

Audio audio; // my mp3 player
String tracks[MAX_TRACKS]; // list of song file names
int trackCount = 0; // how many songs i found
int current = 0; // which song is playing

bool lastPlay = HIGH, lastNext = HIGH; // last state of the two buttons
unsigned long lastPress = 0; // last time a button was pressed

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

void handleButtons() { // checks the two test buttons
  bool p = digitalRead(BTN_PLAY); // read the play/pause button
  bool n = digitalRead(BTN_NEXT); // read the next button
  if (millis() - lastPress > 250) {          // simple debounce
    if (p == LOW && lastPlay == HIGH) { // play/pause just pressed
      audio.pauseResume(); // pause or resume the song
      Serial.println("Button: play/pause"); // tell me
      lastPress = millis(); // remember the time
    } // end of if
    if (n == LOW && lastNext == HIGH) { // next just pressed
      current = (current + 1) % trackCount; // go to the next song (wraps around)
      Serial.println("Button: next"); // tell me
      playCurrent(); // play it
      lastPress = millis(); // remember the time
    } // end of if
  } // end of if
  lastPlay = p; // remember play/pause state
  lastNext = n; // remember next state
} // end of handleButtons

void setup() { // runs one time at startup
  Serial.begin(115200); // start the serial monitor
  delay(1000); // wait a sec

  pinMode(BTN_PLAY, INPUT_PULLUP); // play/pause button input with pull-up
  pinMode(BTN_NEXT, INPUT_PULLUP); // next button input with pull-up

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
