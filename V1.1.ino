//Works for Integration of all modules except vocie

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <MFRC522.h>
#include <SD.h>

// ================= PIN DEFINITIONS =================

// TFT ST7789
#define TFT_CS    5
#define TFT_DC    2
#define TFT_RST   4

// SPI pins
#define SPI_SCK   18
#define SPI_MISO  19
#define SPI_MOSI  23

// RC522 RFID
#define RFID_SS   21
#define RFID_RST  22

// SD card
#define SD_CS     16

// Buttons - active LOW
#define BTN_UP      13
#define BTN_DOWN    14
#define BTN_LEFT    25
#define BTN_RIGHT   26
#define BTN_SELECT  27

// ================= OBJECTS =================

Adafruit_ST7789 tft(TFT_CS, TFT_DC, TFT_RST);
MFRC522 rfid(RFID_SS, RFID_RST);

// ================= MENU =================

const char* menuItems[] = {
  "School",
  "Shop",
  "Bazaar",
  "Hospital"
};

const int menuCount = 4;
int selectedItem = 0;

// ================= RFID VARIABLES =================

String lastUID = "No card scanned";
byte rc522Version = 0;

// ================= SD VARIABLES =================

bool sdReady = false;
String sdStatus = "SD: NOT INITIALIZED";

const char* logFile = "/rfid_log.csv";

// ================= BUTTON VARIABLES =================

unsigned long lastButtonTime = 0;
const unsigned long buttonDebounce = 200;

// ================= SPI MANAGEMENT =================

void deselectAllSPI() {
  digitalWrite(TFT_CS, HIGH);
  digitalWrite(RFID_SS, HIGH);
  digitalWrite(SD_CS, HIGH);
}

// ================= RC522 VERSION =================

void readRC522Version() {
  deselectAllSPI();

  rc522Version = rfid.PCD_ReadRegister(MFRC522::VersionReg);

  Serial.print("RC522 Version: 0x");
  if (rc522Version < 0x10) {
    Serial.print("0");
  }
  Serial.println(rc522Version, HEX);

  digitalWrite(RFID_SS, HIGH);
}

// ================= SD CARD =================

void initializeSD() {
  deselectAllSPI();

  Serial.println("Initializing SD card...");

  if (!SD.begin(SD_CS, SPI, 4000000)) {
    sdReady = false;
    sdStatus = "SD: ERROR";

    Serial.println("SD card initialization failed.");

    deselectAllSPI();
    return;
  }

  sdReady = true;
  sdStatus = "SD: READY";

  Serial.println("SD card initialized.");

  // Create the CSV file and header if it does not exist.
  if (!SD.exists(logFile)) {
    deselectAllSPI();

    File file = SD.open(logFile, FILE_WRITE);

    if (file) {
      file.println("Time_ms,UID");
      file.close();

      Serial.println("Created RFID log file.");
    } else {
      Serial.println("Could not create RFID log file.");
      sdStatus = "SD: FILE ERROR";
    }
  }

  deselectAllSPI();
}

// ================= RFID LOGGING =================

void logUIDToSD(const String& uid) {
  if (!sdReady) {
    Serial.println("SD unavailable. UID not logged.");
    return;
  }

  // Ensure TFT and RC522 are not selected.
  deselectAllSPI();

  File file = SD.open(logFile, FILE_APPEND);

  if (!file) {
    Serial.println("Failed to open RFID log file.");
    sdStatus = "SD: WRITE ERROR";

    deselectAllSPI();
    return;
  }

  file.print(millis());
  file.print(",");
  file.println(uid);

  file.close();

  Serial.print("Logged UID: ");
  Serial.println(uid);

  deselectAllSPI();
}

// ================= TFT DISPLAY =================

void drawMenu() {
  deselectAllSPI();

  tft.fillScreen(ST77XX_BLACK);

  // Header
  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 8);
  tft.println("MANAGEMENT");

  tft.setCursor(8, 30);
  tft.println("SYSTEM");

  // Menu items
  tft.setTextSize(2);

  for (int i = 0; i < menuCount; i++) {
    int y = 62 + (i * 30);

    if (i == selectedItem) {
      tft.fillRoundRect(5, y - 3, 310, 27, 4, ST77XX_BLUE);
      tft.setTextColor(ST77XX_WHITE);
      tft.setCursor(12, y);
      tft.print("> ");
      tft.println(menuItems[i]);
    } else {
      tft.setTextColor(ST77XX_WHITE);
      tft.setCursor(12, y);
      tft.print("  ");
      tft.println(menuItems[i]);
    }
  }

  // Status area
  tft.drawFastHLine(5, 188, 310, tft.color565(80, 80, 80));
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(6, 194);
  tft.print("RC522: 0x");

  if (rc522Version < 0x10) {
    tft.print("0");
  }

  tft.print(rc522Version, HEX);

  tft.setCursor(100, 194);
  tft.print(sdStatus);

  // Last scanned UID
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(6, 210);
  tft.print("Last UID:");

  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(6, 223);
  tft.print(lastUID);

  deselectAllSPI();
}

// ================= RFID SCANNING =================

void scanRFID() {
  // Keep TFT and SD deselected during RFID communication.
  digitalWrite(TFT_CS, HIGH);
  digitalWrite(SD_CS, HIGH);
  digitalWrite(RFID_SS, HIGH);

  if (!rfid.PICC_IsNewCardPresent()) {
    return;
  }

  if (!rfid.PICC_ReadCardSerial()) {
    return;
  }

  String uid = "";

  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) {
      uid += "0";
    }

    uid += String(rfid.uid.uidByte[i], HEX);

    if (i < rfid.uid.size - 1) {
      uid += " ";
    }
  }

  uid.toUpperCase();

  lastUID = uid;

  Serial.print("Card detected. UID: ");
  Serial.println(lastUID);

  // Log the card UID to the SD card.
  logUIDToSD(lastUID);

  // Finish RFID communication.
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  digitalWrite(RFID_SS, HIGH);

  drawMenu();
}

// ================= BUTTON HANDLING =================

void handleButtons() {
  if (millis() - lastButtonTime < buttonDebounce) {
    return;
  }

  bool buttonPressed = false;

  if (digitalRead(BTN_UP) == LOW) {
    selectedItem--;

    if (selectedItem < 0) {
      selectedItem = menuCount - 1;
    }

    buttonPressed = true;
  }
  else if (digitalRead(BTN_DOWN) == LOW) {
    selectedItem++;

    if (selectedItem >= menuCount) {
      selectedItem = 0;
    }

    buttonPressed = true;
  }
  else if (digitalRead(BTN_LEFT) == LOW) {
    selectedItem--;

    if (selectedItem < 0) {
      selectedItem = menuCount - 1;
    }

    buttonPressed = true;
  }
  else if (digitalRead(BTN_RIGHT) == LOW) {
    selectedItem++;

    if (selectedItem >= menuCount) {
      selectedItem = 0;
    }

    buttonPressed = true;
  }
  else if (digitalRead(BTN_SELECT) == LOW) {
    Serial.print("Selected menu: ");
    Serial.println(menuItems[selectedItem]);

    buttonPressed = true;
  }

  if (buttonPressed) {
    lastButtonTime = millis();
    drawMenu();
  }
}

// ================= SETUP =================

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("Management System Starting...");

  // Set all SPI chip-select pins as outputs.
  pinMode(TFT_CS, OUTPUT);
  pinMode(RFID_SS, OUTPUT);
  pinMode(SD_CS, OUTPUT);

  // Deselect every SPI device before starting SPI.
  deselectAllSPI();

  // Buttons
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_SELECT, INPUT_PULLUP);

  // Initialize shared SPI bus.
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, RFID_SS);

  // Initialize RC522.
  deselectAllSPI();

  rfid.PCD_Init();
  delay(100);

  readRC522Version();

  // Initialize TFT.
  deselectAllSPI();

  tft.init(240, 320);
  tft.setRotation(3);
  tft.invertDisplay(false);

  // Initialize SD card after SPI and TFT setup.
  initializeSD();

  // Draw initial menu.
  drawMenu();

  Serial.println("Management System Ready.");
}

// ================= MAIN LOOP =================

void loop() {
  scanRFID();

  handleButtons();

  delay(20);
}
