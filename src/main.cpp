#include <Arduino.h>
#include <Servo.h>
#include <SoftwareSerial.h>
#include <DHT.h>

#define DHT11_PIN 6

// --------------------- Hardware ---------------------
Servo myServo;
SoftwareSerial bt(10,11); // HC-06 RX/TX
DHT dht11(DHT11_PIN, DHT11);

const int redLed     = 2;
const int greenLed   = 4;
const int pushButton = 5;
const int piezo      = 7;    
const int echo       = A1;
const int trig       = 8;

// --------------------- Variables ---------------------
float distance;
float humidity;

long countdownDuration = 10000; // default 10s
long startTime = 0;

// Bluetooth two-step input
bool waitingForTimer = false;

// Servo non-blocking
bool servoMoving = false;
unsigned long servoStartTime = 0;
int servoTarget = 0;

// Piezo non-blocking
unsigned long piezoStart = 0;
bool piezoActive = false;

// --------------------- Setup ---------------------
void setup() {
    myServo.attach(9);
    myServo.write(0);
    pinMode(echo, INPUT);
    pinMode(trig, OUTPUT);
    pinMode(redLed, OUTPUT);
    pinMode(greenLed, OUTPUT);
    pinMode(pushButton, INPUT_PULLUP);
    pinMode(piezo, OUTPUT);

    Serial.begin(9600);
    bt.begin(9600);
    dht11.begin();

    startTime = millis();
}

// --------------------- Ultrasonic ---------------------
float detect() {
    digitalWrite(trig, LOW);
    delayMicroseconds(2);
    digitalWrite(trig, HIGH);
    delayMicroseconds(10);
    digitalWrite(trig, LOW);

    float duration = pulseIn(echo, HIGH);
    distance = (duration * 0.0343) / 2;
    return distance;
}

// --------------------- Alert ---------------------
void alert() {
    distance = detect();

    if (distance >= 4) {
        digitalWrite(greenLed, LOW);
        digitalWrite(redLed, HIGH);

        // Piezo non-blocking
        if (!piezoActive) {
            tone(piezo, 4000);
            piezoStart = millis();
            piezoActive = true;
        }
        bt.println("Time for refill");
    } else {
        digitalWrite(greenLed, HIGH);
        digitalWrite(redLed, LOW);
        noTone(piezo);
        piezoActive = false;
    }

    // Stop piezo after 100ms
    if (piezoActive && millis() - piezoStart >= 100) {
        noTone(piezo);
        piezoActive = false;
    }
}

// --------------------- Bluetooth ---------------------
void bluetooth() {
    while (bt.available()) {
        char cmd = bt.read();

        if (!waitingForTimer) {
            // Step 1: Check for 'H' or 'T'
            if (cmd == 'H') {
                bt.println("Enter timer duration (0-9 minutes):");
                waitingForTimer = true; // now Arduino expects a number
            }
            else if (cmd == 'T') {
                humidity = dht11.readHumidity();
                if (isnan(humidity)) {
                    bt.println("Failed to read sensor");
                } else {
                    bt.print("Humidity: "); bt.print(humidity); bt.println(" %");
                }
            }
            else if (cmd == 'J'){
                bt.println("Current timer is set at(minutes): ");
                bt.println(countdownDuration/60000);
            }else{
                 bt.println("Send 'H' to set timer, 'J' to check timer ,or 'T' for humidity.");
            }
        } 
        else {
            // Step 2: Read single-digit timer input
            if (cmd >= '0' && cmd <= '9') {
                int number = cmd - '0';
                countdownDuration = number * 60000; // minutes -> milliseconds
                bt.print("Timer set to ");
                bt.print(number);
                bt.println(" minutes.");
                waitingForTimer = false; // back to normal mode
            }
            else {
                bt.println("Invalid input. Enter a single digit 0-9.");
            }
        }
    }
}

// --------------------- Servo ---------------------
void startServo(int angle) {
    myServo.write(angle);
    servoTarget = (angle == 90) ? 0 : 90;
    servoStartTime = millis();
    servoMoving = true;
}

void updateServo() {
    if (servoMoving && millis() - servoStartTime >= 500) { // 500ms move
        myServo.write(servoTarget);
        servoMoving = false;
    }
}

// --------------------- Timer ---------------------
void timer() {
    long elapsedTime = millis() - startTime;
    
    // Manual button override
    if (digitalRead(pushButton) == LOW && !servoMoving) {
        startServo(90);
        startTime = millis(); // reset timer
        return;
    }

    // Automatic countdown
    if (elapsedTime >= countdownDuration && !servoMoving) {
        startServo(90);
        startTime = millis();
    }
}

// --------------------- Loop ---------------------
void loop() {
    bluetooth();    // read BT commands
    timer();        // check countdown
    updateServo();  // handle servo non-blocking
    alert();        // ultrasonic + piezo
}
