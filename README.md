# Portable Camera + MP3 Player (ESP32-S3)

ECE 1895 Design Project 3, Mirelle Lozano

A handheld camera and MP3 player on one ESP32-S3-CAM board. Camera mode shows a live preview on a round display and saves photos to a microSD card. Music mode plays MP3s from the same card. A mode button switches between them. Full details are in the final report.


## Files

Everything is in `Software Design Files/`. Each folder is one Arduino sketch.

- `cam_mp3_combined` is the final sketch (camera, music, buttons, mode switching).
- `CameraWebServer` is Espressif's camera example, used to first test the camera (my WiFi details are removed).
- `sdcard_test` is Keyestudio's SD card example, used unmodified.
- The other folders are small test sketches I wrote to check one part at a time: screen, camera, speaker amp, mp3 playback, and buttons.

## To run it

1. Install Arduino IDE and the **esp32 by Espressif** board package (I used core 3.3.12).
2. Install the libraries **GFX Library for Arduino** and **ESP32-audioI2S**.
3. In **Tools**, set: Board **ESP32S3 Dev Module**, Flash Size **16MB**, Partition Scheme **16M Flash (3MB APP/9.9MB FATFS)**, PSRAM **OPI PSRAM**.
4. Put a FAT32 microSD card in the board with a `music` folder of `.mp3` files.
5. Open `cam_mp3_combined.ino`, pick the board's UART (CH340) port, and upload.

## Pins

| Function | GPIO |
|---|---|
| Display (SCL, SDA, DC, RST) | 41, 42, 2, 48 |
| Audio amp (BCLK, LRC, DIN) | 21, 47, 14 |
| Music buttons (resistor ladder) | 1 |
| Shutter button | 3 |
| Mode button | 0 |

The camera and SD card pins are built into the board. Wiring and the resistor ladder are described in the report.
