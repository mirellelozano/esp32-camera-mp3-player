// SD card test (test 2 in my bring-up): writes a file, reads it back, checks it, then deletes it
// this is the example sketch from the Keyestudio MB0184 docs, i used it as-is to check my sd wiring, i did not write it
// source: https://docs.keyestudio.com/projects/MB0184/en/latest/docs/MB0184%20ESP32-S3%20CAM%20Development%20Board.html
// warning: if the card won't mount this sketch tries to FORMAT it, so back up the card first
// the comments on each line are mine, added to explain what the code does

#include "driver/sdmmc_host.h" // esp-idf sd card host driver
#include "driver/sdmmc_defs.h" // sd card definitions
#include "esp_vfs_fat.h" // lets the card show up as a fat file system
#include "sdmmc_cmd.h" // sd card commands
#include <stdio.h> // standard file functions (fopen, fprintf...)
#include <string.h> // string functions
#include <unistd.h> // gives me usleep

// SDIO pin definition - SDIO pins of ESP32-S3
#define SD_CLK_PIN GPIO_NUM_39  // SD card clock
#define SD_CMD_PIN GPIO_NUM_38  // SD card command
#define SD_D0_PIN  GPIO_NUM_40  // SD card data cable 0

// Global variable
bool sdCardAvailable = false; // is the card mounted
sdmmc_card_t* sdCard = nullptr; // holds the card's info

// Function declaration
bool initSDCard(); // mounts the card
bool testSDCard(); // runs the write/read test
void printSDCardInfo(); // prints card name, type, size
void printTestResult(bool result); // prints pass or fail
void unmountSDCard(); // unmounts the card
void runTestCycle(); // runs all the steps in order

void setup() { // runs one time at startup
  // Initialize the serial port
  Serial.begin(115200); // start the serial monitor
  
  // Wait for the serial port to be ready
  while (!Serial) { // keep waiting until it's ready
    usleep(100000); // Wait for 0.1 seconds
  } // end of while
  
  Serial.println("=== SD card offline testing system ==="); // title
  Serial.println("System started, ready for testing...\n"); // tell me it started
  
  // Run the initial test
  runTestCycle(); // run the whole test once
  
  // Prompt the user to retest
  Serial.println("\nTest completed - plug the SD card again and press the RST button on the development board to retest"); // how to run it again
} // end of setup

void loop() { // runs over and over forever
  // The main loop remains idle and does not perform any operations
  delay(1000); // just wait, nothing to do here
} // end of loop

// Complete testing process
void runTestCycle() { // runs every step of the test
  // Initialize the SD card
  Serial.println("1. Start initializing SD card..."); // step 1
  sdCardAvailable = initSDCard(); // try to mount the card
  
  if (sdCardAvailable) { // if it mounted
    // Print the basic information of the SD card
    Serial.println("\n2. Basic information of SD card:"); // step 2
    printSDCardInfo(); // print the card info
    
    // Perform the SD card test
    Serial.println("\n3. Start SD card function test..."); // step 3
    bool testResult = testSDCard(); // run the write/read test
    
    // Print the test results
    printTestResult(testResult); // show pass or fail
    
    // Uninstall the SD card (release resources)
    Serial.println("\n4. Uninstall the SD card"); // step 4
    unmountSDCard(); // unmount the card
  } else { // if it didn't mount
    Serial.println("\nInitialization failed, testing cannot be conducted"); // can't test without the card
  } // end of if/else
} // end of runTestCycle

// Initialize the SD card - SDMMC mode
bool initSDCard() { // mounts the card in sdmmc mode
  Serial.printf("Enabled pins: CLK=%d, CMD=%d, DATA0=%d\n", 
                SD_CLK_PIN, SD_CMD_PIN, SD_D0_PIN); // print the pins i'm using

  // Configure the SDMMC host
  sdmmc_host_t host = SDMMC_HOST_DEFAULT(); // default host settings
  host.max_freq_khz = SDMMC_FREQ_HIGHSPEED; // fastest clock speed
  
  // Configure the SDMMC slot
  sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT(); // default slot settings
  slot_config.clk = (gpio_num_t)SD_CLK_PIN; // clock pin
  slot_config.cmd = (gpio_num_t)SD_CMD_PIN; // command pin
  slot_config.d0 = (gpio_num_t)SD_D0_PIN; // data pin 0
  slot_config.width = 1;  // 1-bit mode
  
  // Mounting failed
  esp_vfs_fat_sdmmc_mount_config_t mount_config = { // mount settings
    .format_if_mount_failed = false, // don't format on the first try
    .max_files = 5, // up to 5 files open at once
    .allocation_unit_size = 16 * 1024 // 16 KB allocation size (used if it formats)
  }; // end of mount_config
  
  esp_err_t ret = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot_config, &mount_config, &sdCard); // try to mount at /sdcard
  
  if (ret != ESP_OK) { // if the mount failed
    Serial.printf("SDMMC mounting failed: 0x%x - %s\n", ret, esp_err_to_name(ret)); // print the error
    
    // Try formatting
    Serial.println("Try formatting SD card..."); // warning: this erases the card
    mount_config.format_if_mount_failed = true; // allow formatting this time
    ret = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot_config, &mount_config, &sdCard); // try again
    
    if (ret != ESP_OK) { // if it still failed
      Serial.printf("Formatting failed.: 0x%x - %s\n", ret, esp_err_to_name(ret)); // print the error
      return false; // give up
    } // end of inner if
  } // end of if
  
  Serial.println("SD card initialized"); // it mounted
  return true; // all good
} // end of initSDCard

  // SD card test function
bool testSDCard() { // writes, reads and checks a test file
  if (!sdCardAvailable) return false; // can't test without a card
  
  String testPath = "/sdcard/test.txt"; // the test file
  bool testPassed = true; // starts as passing
  
  // 1. Delete any possible old test files
  Serial.println("\nTest step 1/4: Delete old test file"); // step 1
  if (remove(testPath.c_str()) != 0) { // try to delete an old file
    if (errno != ENOENT) {  // ENOENT indicates that the file does not exist, which is a normal situation
      Serial.printf("Deletion failed: %s\n", strerror(errno)); // a real error
      testPassed = false; // mark the test as failed
    } else { // the file just wasn't there
      Serial.println("No old files to be deleted"); // that's fine
    } // end of inner if/else
  } else { // the delete worked
    Serial.println("Old file deleted"); // tell me
  } // end of if/else
  
  // 2. Write the test file
  Serial.println("\nTest step 2/4: Write test file"); // step 2
  FILE* file = fopen(testPath.c_str(), "w"); // open the file for writing
  if (!file) { // if it won't open
    Serial.println("Write failed: Unable to create file"); // say so
    return false; // fail
  } // end of if
  
  const char* testContent = "SD card test content: 123456"; // the text to write
  fprintf(file, "%s", testContent); // write the text
  fclose(file); // close the file
  Serial.printf("Written content: %s\n", testContent); // show what was written
  
  // 3. Read the test file
  Serial.println("\nTest step 3/4: Read test file"); // step 3
  file = fopen(testPath.c_str(), "r"); // open the file for reading
  if (!file) { // if it won't open
    Serial.println("Read failed: Unable to open file"); // say so
    return false; // fail
  } // end of if
  
  char content[100] = {0}; // space to hold what i read
  fread(content, 1, sizeof(content)-1, file); // read the file into it
  fclose(file); // close the file
  
  // Remove possible line breaks
  String contentStr = String(content); // turn it into a string
  contentStr.trim(); // cut off extra spaces and line breaks
  Serial.printf("Read the content: %s\n", contentStr.c_str()); // show what was read
  
  // 4. Verify content
  Serial.println("\nTest step 4/4: Verify content consistency"); // step 4
  if (contentStr != testContent) { // if what i read isn't what i wrote
    Serial.println("Content verification failed: Expectations do not match reality"); // say so
    testPassed = false; // mark the test as failed
  } else { // if it matches
    Serial.println("Content verified"); // it worked
  } // end of if/else
  
  // Clean up the test file
  Serial.println("\nClean up test file"); // delete the test file
  if (remove(testPath.c_str()) != 0) { // try to delete it
    Serial.printf("Test file deletion failed: %s\n", strerror(errno)); // say if it failed
    // Deletion failure is not regarded as a test failure
  } else { // the delete worked
    Serial.println("Test file deleted"); // tell me
  } // end of if/else
  
  return testPassed; // give back pass or fail
} // end of testSDCard

// Print the SD card information
void printSDCardInfo() { // prints the card's details
  if (!sdCardAvailable) return; // nothing to print without a card
  
  // Card name
  Serial.printf("Card name: %s\n", sdCard->cid.name); // the card's name
  
  // Card type
  Serial.print("Card type: "); // label
  if (sdCard->ocr & 0x40000000) { // this bit means high capacity
    Serial.println("High capacity(SDHC)/Expanded capacity(SDXC)"); // my 32 GB card is SDHC
  } else { // otherwise
    Serial.println("Standard capacity(SDSC)"); // small old card
  } // end of if/else
  
  // Capacity information
  uint64_t cardSize = (uint64_t)sdCard->csd.capacity * sdCard->csd.sector_size; // sectors x bytes per sector
  Serial.printf("Total capacity: %.2f GB (%.2f MB)\n", 
                (float)cardSize / (1024 * 1024 * 1024),
                (float)cardSize / (1024 * 1024)); // size in GB and MB
  
  // Working frequency
  Serial.printf("Working frequency: %d kHz\n", sdCard->max_freq_khz); // the clock speed it's using
  
  // File system
  Serial.println("File system: FAT32"); // just a label, it doesn't check
  Serial.println("Mount point: /sdcard"); // where the card is mounted
} // end of printSDCardInfo

// Print the test results
void printTestResult(bool result) { // shows pass or fail
  Serial.println("\n======================"); // top border
  if (result) { // if it passed
    Serial.println("===== TEST PASS! ====="); // this is what i wanted to see
  } else { // if it failed
    Serial.println("===== TEST FAILED! ====="); // something's wrong
  } // end of if/else
  Serial.println("======================"); // bottom border
} // end of printTestResult

// Uninstall the SD card
void unmountSDCard() { // unmounts the card
  if (sdCardAvailable) { // only if it's mounted
    esp_vfs_fat_sdmmc_unmount(); // unmount it
    sdCardAvailable = false; // it's not mounted anymore
    Serial.println("SD card uninstalled"); // tell me
  } // end of if
} // end of unmountSDCard
