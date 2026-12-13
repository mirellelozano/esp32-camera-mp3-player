// Tone test: beeps for 1 second and stays quiet for 1 second through the amp and speaker
// this was my first audio test, it checks the amp wiring (BCLK, LRC, DIN) before using any mp3 files or the sd card

#include <ESP_I2S.h> // esp32's built-in i2s library

#define I2S_BCLK 21 // amp bit clock pin
#define I2S_LRC  47 // amp left/right clock pin
#define I2S_DIN  14 // amp data pin

I2SClass i2s; // my i2s output
const int N = 100;          // samples per sine period (about 441 Hz)
int16_t tone_buf[N * 2];    // stereo
int16_t quiet_buf[N * 2];   // same size but all zeros (silence)

void setup() { // runs one time at startup
  Serial.begin(115200); // start the serial monitor
  i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DIN); // tell it which pins the amp is on
  if (!i2s.begin(I2S_MODE_STD, 44100, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) { // start i2s: 44.1 kHz, 16-bit, stereo
    Serial.println("I2S init failed"); // say if it didn't start
    while (1) delay(1000); // stop here forever
  } // end of if
  for (int i = 0; i < N; i++) { // fill the buffers, one sample at a time
    int16_t s = (int16_t)(sin(2.0 * PI * i / N) * 3000);   // low volume
    tone_buf[2 * i] = s; // left channel
    tone_buf[2 * i + 1] = s; // right channel
    quiet_buf[2 * i] = 0; // left channel silent
    quiet_buf[2 * i + 1] = 0; // right channel silent
  } // end of for
  Serial.println("Beeping"); // tell me it's running
} // end of setup

void loop() { // runs over and over forever
  for (int i = 0; i < 440; i++) i2s.write((uint8_t *)tone_buf, sizeof(tone_buf));   // about 1 s beep
  for (int i = 0; i < 440; i++) i2s.write((uint8_t *)quiet_buf, sizeof(quiet_buf)); // about 1 s quiet
} // end of loop