#include "DHT.h"
#include <SoftwareSerial.h>

#define DHTPIN 4
#define DHTTYPE DHT11        // Set for  DHT11 module
#define FAN_PIN LED_BUILTIN  // Onboard LED (Pin 13) on Cytron CT-UNO

DHT dht(DHTPIN, DHTTYPE);
SoftwareSerial bluetooth(2, 3); // CT-UNO Pin 2 -> HC-05 TXD, Pin 3 -> Voltage Divider -> HC-05 RXD

unsigned long lastReadTime = 0;
const unsigned long READ_INTERVAL = 2000; // 2 seconds

void setup() {
  Serial.begin(9600);
  bluetooth.begin(9600);
  dht.begin();

  pinMode(FAN_PIN, OUTPUT);
  digitalWrite(FAN_PIN, LOW);

  Serial.println("DHT11 + HC-05 Bluetooth Monitoring Ready");
}

void loop() {
  // 1. Check for incoming Bluetooth commands immediately
  if (bluetooth.available()) {
    String cmd = bluetooth.readStringUntil('\n');
    cmd.trim();
    cmd.toUpperCase();

    if (cmd == "FAN ON") {
      digitalWrite(FAN_PIN, HIGH);
      bluetooth.println("STATUS: FAN ON");
      Serial.println("Command: FAN ON");
    } else if (cmd == "FAN OFF") {
      digitalWrite(FAN_PIN, LOW);
      bluetooth.println("STATUS: FAN OFF");
      Serial.println("Command: FAN OFF");
    } else if (cmd.length() > 0) {
      bluetooth.println("STATUS: UNKNOWN CMD (" + cmd + ")");
    }
  }

  // 2. Read and send temperature every 2 seconds
  if (millis() - lastReadTime >= READ_INTERVAL) {
    lastReadTime = millis();

    float temp = dht.readTemperature(); // Celsius
    float hum = dht.readHumidity();

    if (!isnan(temp) && !isnan(hum)) {
      // Send clean numeric value for Python parsing
      bluetooth.println(temp, 2);

      // Debug printout over USB
      Serial.print("Temp: ");
      Serial.print(temp, 2);
      Serial.print(" C | Hum: ");
      Serial.print(hum, 1);
      Serial.println(" %");
    } else {
      Serial.println("Failed to read from DHT11 sensor!");
    }
  }
}