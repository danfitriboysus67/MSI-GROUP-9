#include <SoftwareSerial.h>
#include "HUSKYLENS.h"

HUSKYLENS huskylens;
SoftwareSerial mySerial(4, 5); // RX = D4 (Green/TX), TX = D5 (Blue/RX)

const int LED_RED   = 8;
const int LED_GREEN = 9;
const int LED_BLUE  = 10;
const int LED_WHITE = 11;

const int NUM_SAMPLES = 20;
unsigned long lastPollTime = 0;
int failStreak = 0;

// Uses Flash-safe C-strings instead of String to prevent Uno RAM crashes
const char* getColorName(int id) {
  if (id == 1) return "RED";
  if (id == 2) return "GREEN";
  if (id == 3) return "BLUE";
  return "OTHER/NONE";
}

void setLEDs(int id) {
  bool isRGB = (id == 1 || id == 2 || id == 3);
  digitalWrite(LED_RED,   id == 1 ? HIGH : LOW);
  digitalWrite(LED_GREEN, id == 2 ? HIGH : LOW);
  digitalWrite(LED_BLUE,  id == 3 ? HIGH : LOW);
  digitalWrite(LED_WHITE, isRGB   ? LOW  : HIGH);
}

void drainSoftwareSerial() {
  while (mySerial.available() > 0) {
    mySerial.read();
  }
}

void runAccuracyTest(int targetID) {
  int correctCount = 0;
  int wrongIDCount = 0;
  int missedCount  = 0;
  unsigned long totalLatency = 0;
  unsigned long sumWidth = 0;
  unsigned long sumHeight = 0;
  int boxCount = 0;

  Serial.println();
  Serial.println(F("=========================================="));
  Serial.print(F("TESTING ACCURACY FOR ID "));
  Serial.print(targetID);
  Serial.print(F(" ("));
  Serial.print(getColorName(targetID));
  Serial.println(F(")"));
  Serial.println(F("Hold the colored object steady..."));
  Serial.println(F("=========================================="));
  Serial.flush(); // Finish USB TX before SoftwareSerial starts

  for (int i = 1; i <= NUM_SAMPLES; i++) {
    drainSoftwareSerial();

    unsigned long startTime = millis();
    bool reqOK = huskylens.request();
    unsigned long latency = millis() - startTime;
    totalLatency += latency;

    bool foundTarget = false;
    bool foundWrong  = false;
    int wrongID      = 0;

    if (reqOK) {
      while (huskylens.available()) {
        HUSKYLENSResult result = huskylens.read();
        if (result.command == COMMAND_RETURN_BLOCK) {
          if (result.ID == targetID) {
            foundTarget = true;
            sumWidth  += result.width;
            sumHeight += result.height;
            boxCount++;
          } else if (result.ID >= 1 && result.ID <= 3) {
            foundWrong = true;
            wrongID = result.ID;
          }
        }
      }
    }

    if (foundTarget && !foundWrong) {
      correctCount++;
      setLEDs(targetID);
      Serial.print(F("Sample ")); Serial.print(i); Serial.print(F("/")); Serial.print(NUM_SAMPLES);
      Serial.print(F(": PASS (")); Serial.print(getColorName(targetID));
      Serial.print(F(") | Latency: ")); Serial.print(latency); Serial.println(F(" ms"));
    } else if (foundWrong) {
      wrongIDCount++;
      setLEDs(wrongID);
      Serial.print(F("Sample ")); Serial.print(i); Serial.print(F("/")); Serial.print(NUM_SAMPLES);
      Serial.print(F(": WRONG ID (Got ")); Serial.print(getColorName(wrongID));
      Serial.print(F(") | Latency: ")); Serial.print(latency); Serial.println(F(" ms"));
    } else {
      missedCount++;
      setLEDs(0);
      Serial.print(F("Sample ")); Serial.print(i); Serial.print(F("/")); Serial.print(NUM_SAMPLES);
      Serial.print(F(": MISSED (No RGB detection) | Latency: ")); Serial.print(latency); Serial.println(F(" ms"));
    }

    Serial.flush(); // Wait for USB TX to finish so SoftwareSerial won't drop bytes
    delay(80);
  }

  float accuracy   = (correctCount * 100.0) / NUM_SAMPLES;
  float avgLatency = (float)totalLatency / NUM_SAMPLES;
  float avgWidth   = (boxCount > 0) ? (float)sumWidth / boxCount : 0.0;
  float avgHeight  = (boxCount > 0) ? (float)sumHeight / boxCount : 0.0;

  Serial.println(F("-------------- TEST SUMMARY --------------"));
  Serial.print(F("Target Color   : ID ")); Serial.print(targetID);
  Serial.print(F(" (")); Serial.print(getColorName(targetID)); Serial.println(F(")"));
  Serial.print(F("Correct        : ")); Serial.print(correctCount); Serial.print(F("/")); Serial.println(NUM_SAMPLES);
  Serial.print(F("Wrong ID       : ")); Serial.println(wrongIDCount);
  Serial.print(F("Missed Frames  : ")); Serial.println(missedCount);
  Serial.print(F("Accuracy       : ")); Serial.print(accuracy, 2); Serial.println(F(" %"));
  Serial.print(F("Avg Latency    : ")); Serial.print(avgLatency, 2); Serial.println(F(" ms"));
  Serial.print(F("Avg Box (WxH)  : ")); Serial.print(avgWidth, 1); Serial.print(F(" x ")); Serial.println(avgHeight, 1);
  Serial.println(F("------------------------------------------"));
  Serial.flush();

  while (Serial.available() > 0) {
    Serial.read();
  }
}

void setup() {
  Serial.begin(9600);
  mySerial.begin(9600);

  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  pinMode(LED_WHITE, OUTPUT);

  setLEDs(0);

  while (!huskylens.begin(mySerial)) {
    Serial.println(F("HuskyLens not connected! Check D4/D5 wiring & Protocol -> Serial 9600."));
    Serial.flush();
    delay(500);
  }

  huskylens.writeAlgorithm(ALGORITHM_COLOR_RECOGNITION);
  Serial.println(F("HuskyLens Ready (ID1=RED, ID2=GREEN, ID3=BLUE, Other=WHITE LED)"));
  Serial.println(F("Type 1 (Red), 2 (Green), or 3 (Blue) and press Enter to run a 20-sample accuracy test."));
  Serial.flush();
}

void loop() {
  // Immediately check for PyCharm benchmark command
  if (Serial.available() > 0) {
    char cmd = Serial.read();
    if (cmd == '1') {
      runAccuracyTest(1);
      return;
    } else if (cmd == '2') {
      runAccuracyTest(2);
      return;
    } else if (cmd == '3') {
      runAccuracyTest(3);
      return;
    }
  }

  // Update LEDs live every 120 ms WITHOUT flooding USB Serial
  if (millis() - lastPollTime >= 120) {
    lastPollTime = millis();
    drainSoftwareSerial();

    if (!huskylens.request()) {
      failStreak++;
      if (failStreak >= 10) {
        // Attempt silent recovery if UART desynced
        huskylens.begin(mySerial);
        failStreak = 0;
      }
      return;
    }
    failStreak = 0;

    bool redOn   = false;
    bool greenOn = false;
    bool blueOn  = false;

    while (huskylens.available()) {
      HUSKYLENSResult result = huskylens.read();
      if (result.command == COMMAND_RETURN_BLOCK) {
        if (result.ID == 1)      redOn   = true;
        else if (result.ID == 2) greenOn = true;
        else if (result.ID == 3) blueOn  = true;
      }
    }

    digitalWrite(LED_RED,   redOn   ? HIGH : LOW);
    digitalWrite(LED_GREEN, greenOn ? HIGH : LOW);
    digitalWrite(LED_BLUE,  blueOn  ? HIGH : LOW);
    digitalWrite(LED_WHITE, (!redOn && !greenOn && !blueOn) ? HIGH : LOW);
  }
}