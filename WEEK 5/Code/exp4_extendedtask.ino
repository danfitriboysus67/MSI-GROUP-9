// Pin mappings based on L298P shield specifications[cite: 6]
const int ENA = 3;  // PWM (Speed A - Left Motor)
const int IN1 = 12; // Motor A Direction 1
const int IN2 = 13; // Motor A Direction 2

const int ENB = 5;  // PWM (Speed B - Right Motor)
const int IN3 = 10; // Motor B Direction 1
const int IN4 = 11; // Motor B Direction 2

void setup() {
  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
}

void loop() {
  // Example usage: Move forward at full speed
  driveRobot(255, 255); 
  delay(2000);
  
  // Example usage: Turn right (left motor forward, right motor reverse)
  driveRobot(150, -150); 
  delay(2000);
  
  // Example usage: Stop
  driveRobot(0, 0);
  delay(2000);
}

void driveRobot(int speedLeft, int speedRight) {
  // Handle Left Motor (Motor A)
  if (speedLeft >= 0) {
    digitalWrite(IN1, HIGH);
    digitalWrite(IN2, LOW);
    analogWrite(ENA, speedLeft);
  } else {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, HIGH);
    analogWrite(ENA, -speedLeft); // Convert to positive integer for PWM
  }

  // Handle Right Motor (Motor B)
  if (speedRight >= 0) {
    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
    analogWrite(ENB, speedRight);
  } else {
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, HIGH);
    analogWrite(ENB, -speedRight); // Convert to positive integer for PWM
  }
}