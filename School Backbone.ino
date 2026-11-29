//SchoolWorking
// Management System
// RFID Login + Role-Based Menus + SD Card User Database
// Registration is disabled for the demo.
// Voice module is not included yet.

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <MFRC522.h>
#include <SD.h>
#include <ctype.h>

// ================= PIN DEFINITIONS =================

// TFT ST7789
#define TFT_CS    5
#define TFT_DC    2
#define TFT_RST   4

// Shared SPI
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

// ================= MODULES =================

const char* moduleItems[] = {
  "School",
  "Food Shop",
  "Bazaar",
  "Hospital"
};

const int moduleCount = 4;
int selectedModule = 0;

// ================= SCREEN STATES =================

enum ScreenState {
  HOME_SCREEN,
  AUTH_SCREEN,
  WAIT_CARD_SCREEN,
  ROLE_MENU_SCREEN,
  MESSAGE_SCREEN,
};

ScreenState currentScreen = HOME_SCREEN;
ScreenState messageReturnScreen = HOME_SCREEN;

// ================= USER VARIABLES =================

String lastUID = "No card scanned";

String currentUserName = "";
String currentUserRole = "";
String currentUserUID = "";

byte rc522Version = 0;

// ================= SD VARIABLES =================

bool sdReady = false;
bool usersFileReady = false;

String sdStatus = "SD: NOT READY";

const char* usersFile = "/users.csv";
const char* logFile = "/rfid_log.csv";

// ================= MENU VARIABLES =================

int authSelection = 1;
int roleMenuSelection = 0;

const char* authItems[] = {
  "Register",
  "Login",
  "Back"
};

const int authItemCount = 3;

// ================= BUTTON VARIABLES =================

unsigned long lastButtonTime = 0;
const unsigned long buttonDebounce = 200;

// ================= MESSAGE VARIABLES =================

String currentMessage = "";
unsigned long messageUntil = 0;

// ================= SPI MANAGEMENT =================

void deselectAllSPI() {
  digitalWrite(TFT_CS, HIGH);
  digitalWrite(RFID_SS, HIGH);
  digitalWrite(SD_CS, HIGH);
}

// ================= UID NORMALIZATION =================

String normalizeUID(String uid) {
  String result = "";

  uid.toUpperCase();

  for (unsigned int i = 0; i < uid.length(); i++) {
    char c = uid.charAt(i);

    if (isxdigit((unsigned char)c)) {
      result += c;
    }
  }

  return result;
}

// ================= CSV FIELD CLEANING =================

String cleanCSVField(String field) {
  field.trim();

  if (field.length() >= 2) {
    if (field.startsWith("\"") && field.endsWith("\"")) {
      field = field.substring(1, field.length() - 1);
    }
  }

  field.trim();
  return field;
}

// ================= RC522 VERSION =================

void readRC522Version() {
  digitalWrite(TFT_CS, HIGH);
  digitalWrite(SD_CS, HIGH);

  rc522Version = rfid.PCD_ReadRegister(MFRC522::VersionReg);

  Serial.print("RC522 Version: 0x");

  if (rc522Version < 0x10) {
    Serial.print("0");
  }

  Serial.println(rc522Version, HEX);

  digitalWrite(RFID_SS, HIGH);
}

// ================= SD CARD INITIALIZATION =================

void initializeSD() {
  deselectAllSPI();

  Serial.println("Initializing SD card...");

  if (!SD.begin(SD_CS, SPI, 4000000)) {
    sdReady = false;
    usersFileReady = false;
    sdStatus = "SD: ERROR";

    Serial.println("SD initialization failed.");

    deselectAllSPI();
    return;
  }

  sdReady = true;
  sdStatus = "SD: READY";

  Serial.println("SD card initialized.");

  // Check user database.
  usersFileReady = SD.exists(usersFile);

  if (usersFileReady) {
    Serial.println("users.csv found.");
  } else {
    Serial.println("WARNING: users.csv not found.");
  }

  // Create RFID log if it does not exist.
  if (!SD.exists(logFile)) {
    File file = SD.open(logFile, FILE_WRITE);

    if (file) {
      file.println("Time_ms,UID");
      file.close();

      Serial.println("Created rfid_log.csv.");
    } else {
      Serial.println("Could not create RFID log.");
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

  digitalWrite(TFT_CS, HIGH);
  digitalWrite(RFID_SS, HIGH);

  File file = SD.open(logFile, FILE_APPEND);

  if (!file) {
    Serial.println("Could not open RFID log.");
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

// ================= USER DATABASE LOOKUP =================

// users.csv format:
// UID,Name,Role,Status
//
// Example:
// B1 F5 77 05,Anvay,Admin,Active
// 12 34 56 78,Teacher,Teacher,Active
// AB CD EF 12,Student,Student,Active

bool findUserByUID(
  const String& scannedUID,
  String& foundName,
  String& foundRole
) {
  if (!sdReady) {
    Serial.println("Cannot read users.csv: SD unavailable.");
    return false;
  }

  digitalWrite(TFT_CS, HIGH);
  digitalWrite(RFID_SS, HIGH);

  File file = SD.open(usersFile, FILE_READ);

  if (!file) {
    Serial.println("Could not open users.csv.");
    deselectAllSPI();
    return false;
  }

  String targetUID = normalizeUID(scannedUID);

  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();

    if (line.length() == 0) {
      continue;
    }

    // Remove UTF-8 BOM if present.
    line.replace("\xEF\xBB\xBF", "");

    // Skip header.
    if (line.startsWith("UID,") || line.startsWith("uid,")) {
      continue;
    }

    int comma1 = line.indexOf(',');
    int comma2 = line.indexOf(',', comma1 + 1);
    int comma3 = line.indexOf(',', comma2 + 1);

    if (comma1 < 0 || comma2 < 0 || comma3 < 0) {
      continue;
    }

    String fileUID = cleanCSVField(line.substring(0, comma1));
    String fileName = cleanCSVField(
      line.substring(comma1 + 1, comma2)
    );
    String fileRole = cleanCSVField(
      line.substring(comma2 + 1, comma3)
    );
    String fileStatus = cleanCSVField(
      line.substring(comma3 + 1)
    );

    fileRole.toUpperCase();
    fileStatus.toUpperCase();

    if (normalizeUID(fileUID) == targetUID) {
      if (fileStatus != "ACTIVE") {
        Serial.println("User account is not active.");
        file.close();
        deselectAllSPI();
        return false;
      }

      foundName = fileName;
      foundRole = fileRole;

      file.close();
      deselectAllSPI();

      return true;
    }
  }

  file.close();
  deselectAllSPI();

  return false;
}

// ================= ROLE MENUS =================

// These are menu labels for the authentication milestone.
// The actual module functions will be implemented later.

const char* const* getRoleMenu(
  int module,
  const String& role,
  int& itemCount
) {
  static const char* schoolAdmin[] = {
    "User Management",
    "Student Records",
    "Teacher Records",
    "Attendance",
    "Back / Logout"
  };

  static const char* schoolTeacher[] = {
    "Attendance",
    "Student Records",
    "Class Records",
    "Back / Logout"
  };

  static const char* schoolStudent[] = {
    "My Profile",
    "My Attendance",
    "My Classes",
    "Back / Logout"
  };

  static const char* shopAdmin[] = {
    "Inventory",
    "Sales Reports",
    "Staff Management",
    "Back / Logout"
  };

  static const char* shopTeacher[] = {
    "Browse Items",
    "My Orders",
    "My Account",
    "Back / Logout"
  };

  static const char* shopStudent[] = {
    "Browse Items",
    "My Orders",
    "My Account",
    "Back / Logout"
  };

  static const char* bazaarAdmin[] = {
    "Manage Listings",
    "Transactions",
    "Vendor Management",
    "Back / Logout"
  };

  static const char* bazaarTeacher[] = {
    "Browse Bazaar",
    "My Orders",
    "My Account",
    "Back / Logout"
  };

  static const char* bazaarStudent[] = {
    "Browse Bazaar",
    "My Orders",
    "My Account",
    "Back / Logout"
  };

  static const char* hospitalAdmin[] = {
    "Patient Records",
    "Staff Management",
    "Appointments",
    "Back / Logout"
  };

  static const char* hospitalTeacher[] = {
    "Staff Services",
    "Appointments",
    "My Account",
    "Back / Logout"
  };

  static const char* hospitalStudent[] = {
    "Patient Services",
    "My Appointments",
    "My Account",
    "Back / Logout"
  };

  bool isAdmin = role == "ADMIN";
  bool isTeacher = role == "TEACHER";
  bool isStudent = role == "STUDENT";

  if (module == 0) {
    if (isAdmin) {
      itemCount = 5;
      return schoolAdmin;
    }

    if (isTeacher) {
      itemCount = 4;
      return schoolTeacher;
    }

    if (isStudent) {
      itemCount = 4;
      return schoolStudent;
    }
  }

  if (module == 1) {
    if (isAdmin) {
      itemCount = 4;
      return shopAdmin;
    }

    if (isTeacher) {
      itemCount = 4;
      return shopTeacher;
    }

    if (isStudent) {
      itemCount = 4;
      return shopStudent;
    }
  }

  if (module == 2) {
    if (isAdmin) {
      itemCount = 4;
      return bazaarAdmin;
    }

    if (isTeacher) {
      itemCount = 4;
      return bazaarTeacher;
    }

    if (isStudent) {
      itemCount = 4;
      return bazaarStudent;
    }
  }

  if (module == 3) {
    if (isAdmin) {
      itemCount = 4;
      return hospitalAdmin;
    }

    if (isTeacher) {
      itemCount = 4;
      return hospitalTeacher;
    }

    if (isStudent) {
      itemCount = 4;
      return hospitalStudent;
    }
  }

  itemCount = 1;

  static const char* invalidMenu[] = {
    "Back / Logout"
  };

  return invalidMenu;
}

// ================= HOME SCREEN =================

void drawMenu() {
  deselectAllSPI();

  tft.fillScreen(ST77XX_BLACK);

  tft.setTextWrap(false);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 8);
  tft.println("MANAGEMENT");

  tft.setCursor(8, 29);
  tft.println("SYSTEM");

  tft.setTextSize(2);

  for (int i = 0; i < moduleCount; i++) {
    int y = 55 + (i * 30);

    if (i == selectedModule) {
      tft.fillRoundRect(
        5, y - 3, 310, 27, 4, ST77XX_BLUE
      );

      tft.setTextColor(ST77XX_WHITE);
      tft.setCursor(12, y);
      tft.print("> ");
      tft.println(moduleItems[i]);
    } else {
      tft.setTextColor(ST77XX_WHITE);
      tft.setCursor(12, y);
      tft.print("  ");
      tft.println(moduleItems[i]);
    }
  }

  tft.drawFastHLine(
    5, 180, 310, tft.color565(80, 80, 80)
  );

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);

  tft.setCursor(6, 187);
  tft.print("RC522: 0x");

  if (rc522Version < 0x10) {
    tft.print("0");
  }

  tft.print(rc522Version, HEX);

  tft.setCursor(110, 187);
  tft.print(sdStatus);

  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(6, 201);
  tft.print("Last UID:");

  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(6, 214);
  tft.print(lastUID);

  deselectAllSPI();
}

// ================= AUTH SCREEN =================

void drawAuthScreen() {
  deselectAllSPI();

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 10);
  tft.println(moduleItems[selectedModule]);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 38);
  tft.println("Choose an option");

  tft.setTextSize(2);

  for (int i = 0; i < authItemCount; i++) {
    int y = 75 + (i * 35);

    if (i == authSelection) {
      tft.fillRoundRect(
        5, y - 3, 310, 27, 4, ST77XX_BLUE
      );

      tft.setTextColor(ST77XX_WHITE);
      tft.setCursor(12, y);
      tft.print("> ");
      tft.println(authItems[i]);
    } else {
      tft.setTextColor(ST77XX_WHITE);
      tft.setCursor(12, y);
      tft.print("  ");
      tft.println(authItems[i]);
    }
  }

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(8, 215);
  tft.println("Registration disabled for demo");

  deselectAllSPI();
}

// ================= RFID LOGIN SCREEN =================

void drawWaitCardScreen() {
  deselectAllSPI();

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(true);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 10);
  tft.println("RFID LOGIN");

  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 60);
  tft.println("Scan your card");

  tft.setTextSize(1);
  tft.setCursor(8, 105);
  tft.println(moduleItems[selectedModule]);

  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(8, 190);
  tft.println("LEFT = Cancel");

  tft.setTextWrap(false);

  deselectAllSPI();
}

// ================= ROLE MENU SCREEN =================

void drawRoleMenu() {
  deselectAllSPI();

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);

  int itemCount = 0;

  const char* const* items = getRoleMenu(
    selectedModule,
    currentUserRole,
    itemCount
  );

  if (roleMenuSelection >= itemCount) {
    roleMenuSelection = 0;
  }

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 5);
  tft.println(moduleItems[selectedModule]);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(8, 27);
  tft.print(currentUserName);
  tft.print(" - ");
  tft.println(currentUserRole);

  tft.setTextSize(2);

  for (int i = 0; i < itemCount; i++) {
    int y = 53 + (i * 29);

    if (i == roleMenuSelection) {
      tft.fillRoundRect(
        5, y - 3, 310, 26, 4, ST77XX_BLUE
      );

      tft.setTextColor(ST77XX_WHITE);
      tft.setCursor(12, y);
      tft.print("> ");
      tft.println(items[i]);
    } else {
      tft.setTextColor(ST77XX_WHITE);
      tft.setCursor(12, y);
      tft.print("  ");
      tft.println(items[i]);
    }
  }

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(8, 218);
  tft.println("LEFT = Logout");

  deselectAllSPI();
}

// ================= MESSAGE SCREEN =================

void drawMessageScreen() {
  deselectAllSPI();

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(true);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(8, 20);
  tft.println("Management");

  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 65);
  tft.println(currentMessage);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(8, 210);
  tft.println("Please wait...");

  tft.setTextWrap(false);

  deselectAllSPI();
}

void showMessage(
  const String& message,
  ScreenState returnScreen,
  unsigned long duration = 2000
) {
  currentMessage = message;
  messageReturnScreen = returnScreen;
  messageUntil = millis() + duration;

  currentScreen = MESSAGE_SCREEN;

  drawMessageScreen();
}

// ================= DRAW CURRENT SCREEN =================

void drawCurrentScreen() {
  switch (currentScreen) {
    case HOME_SCREEN:
      drawMenu();
      break;

    case AUTH_SCREEN:
      drawAuthScreen();
      break;

    case WAIT_CARD_SCREEN:
      drawWaitCardScreen();
      break;

    case ROLE_MENU_SCREEN:
      drawRoleMenu();
      break;

    case MESSAGE_SCREEN:
      drawMessageScreen();
      break;
  }
}

// ================= AUTHENTICATION =================

void authenticateCard(const String& uid) {
  if (!sdReady) {
    showMessage(
      "SD card unavailable",
      WAIT_CARD_SCREEN
    );
    return;
  }

  if (!usersFileReady || !SD.exists(usersFile)) {
    showMessage(
      "users.csv missing",
      WAIT_CARD_SCREEN
    );
    return;
  }

  String userName = "";
  String userRole = "";

  bool found = findUserByUID(
    uid,
    userName,
    userRole
  );

  if (!found) {
    Serial.println("Access denied: UID not found or inactive.");

    showMessage(
      "User not found or inactive",
      WAIT_CARD_SCREEN
    );

    return;
  }

  userRole.toUpperCase();

  if (
    userRole != "ADMIN" &&
    userRole != "TEACHER" &&
    userRole != "STUDENT"
  ) {
    showMessage(
      "Invalid user role",
      WAIT_CARD_SCREEN
    );
    return;
  }

  currentUserName = userName;
  currentUserRole = userRole;
  currentUserUID = uid;

  roleMenuSelection = 0;
  currentScreen = ROLE_MENU_SCREEN;

  Serial.println("LOGIN SUCCESS");
  Serial.print("Name: ");
  Serial.println(currentUserName);
  Serial.print("Role: ");
  Serial.println(currentUserRole);
  Serial.print("Module: ");
  Serial.println(moduleItems[selectedModule]);

  drawRoleMenu();
}

// ================= RFID SCANNING =================

void scanRFID() {
  // Keep other SPI devices deselected.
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

  // End RFID communication before using SD.
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  digitalWrite(RFID_SS, HIGH);

  // Keep scan logging.
  logUIDToSD(lastUID);

  // Authenticate only when Login has been selected.
  if (currentScreen == WAIT_CARD_SCREEN) {
    authenticateCard(lastUID);
  } else {
    drawCurrentScreen();
  }
}

// ================= BUTTON ENUM =================

enum ButtonType {
  NO_BUTTON,
  BUTTON_UP,
  BUTTON_DOWN,
  BUTTON_LEFT,
  BUTTON_RIGHT,
  BUTTON_SELECT
};
int readButton() {
  if (millis() - lastButtonTime < buttonDebounce) {
    return NO_BUTTON;
  }

  ButtonType pressed = NO_BUTTON;

  if (digitalRead(BTN_UP) == LOW) {
    pressed = BUTTON_UP;
  }
  else if (digitalRead(BTN_DOWN) == LOW) {
    pressed = BUTTON_DOWN;
  }
  else if (digitalRead(BTN_LEFT) == LOW) {
    pressed = BUTTON_LEFT;
  }
  else if (digitalRead(BTN_RIGHT) == LOW) {
    pressed = BUTTON_RIGHT;
  }
  else if (digitalRead(BTN_SELECT) == LOW) {
    pressed = BUTTON_SELECT;
  }

  if (pressed != NO_BUTTON) {
    lastButtonTime = millis();
  }

  return pressed;
}

// ================= BUTTON HANDLING =================

void handleButtons() {
  int button = readButton();

  if (button == NO_BUTTON) {
    return;
  }

  // ---------- HOME ----------
  if (currentScreen == HOME_SCREEN) {
    if (
      button == BUTTON_UP ||
      button == BUTTON_LEFT
    ) {
      selectedModule--;

      if (selectedModule < 0) {
        selectedModule = moduleCount - 1;
      }

      drawMenu();
    }
    else if (
      button == BUTTON_DOWN ||
      button == BUTTON_RIGHT
    ) {
      selectedModule++;

      if (selectedModule >= moduleCount) {
        selectedModule = 0;
      }

      drawMenu();
    }
    else if (button == BUTTON_SELECT) {
      authSelection = 1;
      currentScreen = AUTH_SCREEN;
      drawAuthScreen();
    }

    return;
  }

  // ---------- REGISTER / LOGIN ----------
  if (currentScreen == AUTH_SCREEN) {
    if (
      button == BUTTON_UP ||
      button == BUTTON_LEFT
    ) {
      authSelection--;

      if (authSelection < 0) {
        authSelection = authItemCount - 1;
      }

      drawAuthScreen();
    }
    else if (
      button == BUTTON_DOWN ||
      button == BUTTON_RIGHT
    ) {
      authSelection++;

      if (authSelection >= authItemCount) {
        authSelection = 0;
      }

      drawAuthScreen();
    }
    else if (button == BUTTON_SELECT) {
      if (authSelection == 0) {
        showMessage(
          "Registration disabled for demo",
          AUTH_SCREEN
        );
      }
      else if (authSelection == 1) {
        currentScreen = WAIT_CARD_SCREEN;
        drawWaitCardScreen();
      }
      else {
        currentScreen = HOME_SCREEN;
        drawMenu();
      }
    }

    return;
  }

  // ---------- WAITING FOR CARD ----------
  if (currentScreen == WAIT_CARD_SCREEN) {
    if (button == BUTTON_LEFT) {
      currentScreen = AUTH_SCREEN;
      drawAuthScreen();
    }

    return;
  }

  // ---------- ROLE MENU ----------
  if (currentScreen == ROLE_MENU_SCREEN) {
    int itemCount = 0;

    const char* const* items = getRoleMenu(
      selectedModule,
      currentUserRole,
      itemCount
    );

    if (
      button == BUTTON_UP ||
      button == BUTTON_LEFT
    ) {
      if (button == BUTTON_LEFT) {
        currentUserName = "";
        currentUserRole = "";
        currentUserUID = "";

        currentScreen = HOME_SCREEN;
        drawMenu();
        return;
      }

      roleMenuSelection--;

      if (roleMenuSelection < 0) {
        roleMenuSelection = itemCount - 1;
      }

      drawRoleMenu();
    }
    else if (
      button == BUTTON_DOWN ||
      button == BUTTON_RIGHT
    ) {
      roleMenuSelection++;

      if (roleMenuSelection >= itemCount) {
        roleMenuSelection = 0;
      }

      drawRoleMenu();
    }
    else if (button == BUTTON_SELECT) {
      if (String(items[roleMenuSelection]) == "Back / Logout") {
        currentUserName = "";
        currentUserRole = "";
        currentUserUID = "";

        currentScreen = HOME_SCREEN;
        drawMenu();
      } else {
        Serial.print("Selected role menu item: ");
        Serial.println(items[roleMenuSelection]);

        showMessage(
          "Feature not implemented yet",
          ROLE_MENU_SCREEN
        );
      }
    }

    return;
  }
}

// ================= SETUP =================

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("Management System Starting...");

  // SPI chip-select pins.
  pinMode(TFT_CS, OUTPUT);
  pinMode(RFID_SS, OUTPUT);
  pinMode(SD_CS, OUTPUT);

  deselectAllSPI();

  // Buttons.
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_SELECT, INPUT_PULLUP);

  // Initialize shared SPI bus.
  SPI.begin(
    SPI_SCK,
    SPI_MISO,
    SPI_MOSI,
    RFID_SS
  );

  // Initialize TFT.
  deselectAllSPI();

  tft.init(240, 320);
  tft.setRotation(3);
  tft.invertDisplay(false);

  // Initialize RC522.
  deselectAllSPI();

  rfid.PCD_Init();
  delay(100);

  readRC522Version();

  // Initialize SD card.
  initializeSD();

  // Show home screen.
  currentScreen = HOME_SCREEN;
  drawMenu();

  Serial.println("Management System Ready.");
}

// ================= MAIN LOOP =================

void loop() {
  // Scan RFID continuously, as in your working version.
  scanRFID();

  // Handle buttons.
  handleButtons();

  // Return from timed message.
  if (currentScreen == MESSAGE_SCREEN) {
    if ((long)(millis() - messageUntil) >= 0) {
      currentScreen = messageReturnScreen;
      drawCurrentScreen();
    }
  }

  delay(20);
}
