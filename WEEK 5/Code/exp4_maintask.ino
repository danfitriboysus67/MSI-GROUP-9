const int ENA = 3;  // PWM (Speed A)
const int IN1 = 12; // Motor A Direction 1
const int IN2 = 13; // Motor A Direction 2

void setup() {
  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
}

void loop() {
  // Move forward at specific PWM
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  analogWrite(ENA, 255); 
  delay(2000);

  // Dynamic Braking
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, HIGH);
  analogWrite(ENA, 255);
  delay(1000);
}