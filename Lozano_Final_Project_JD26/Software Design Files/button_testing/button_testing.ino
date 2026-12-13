// Button test: prints the ladder voltage and shows when the shutter and mode buttons are pressed

#define LADDER_PIN  1 // play/pause, next, previous
#define SHUTTER_PIN 3 // camera button to GND
#define MODE_PIN    0 // mode button to GND (shares BOOT)

void setup() 
{ // runs one time at startup
  Serial.begin(115200); // start the serial monitor
  analogReadResolution(12); // 12-bit readings (0 to 4095)
  analogSetPinAttenuation(LADDER_PIN, ADC_11db); // lets the pin read up to about 3.3V
  pinMode(LADDER_PIN, INPUT); // music buttons pin is an input
  pinMode(SHUTTER_PIN, INPUT_PULLUP); // camera button input with the internal pull-up
  pinMode(MODE_PIN, INPUT_PULLUP); // mode button input with the internal pull-up
} // end of setup

void loop() 
{ // runs over and over forever
  long sum = 0; // adds up the readings
  for (int i = 0; i < 16; i++) 
  { // read the ladder 16 times
    sum += analogReadMilliVolts(LADDER_PIN); // add this reading (in mV)
    delayMicroseconds(200); // tiny wait between readings
  } 
  Serial.printf("ladder: %ld mV   shutter(GPIO3): %s   mode(GPIO0): %s\n", // print one line of results
                sum / 16, // average of the 16 readings
                digitalRead(SHUTTER_PIN) == LOW ? "PRESSED" : "-", // LOW means the camera button is pressed
                digitalRead(MODE_PIN) == LOW ? "PRESSED" : "-"); // LOW means the mode button is pressed
  delay(150); // wait a bit so the monitor isn't flooded
} // end of loop
