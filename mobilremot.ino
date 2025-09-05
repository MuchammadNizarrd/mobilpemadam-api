#include "DabbleESP32.h"
#include "ESP32Servo.h"

// Motor pins
#define IN1 13
#define IN2 12
#define IN3 14
#define IN4 27

#define ENA 26  // PWM A
#define ENB 25  // PWM B
#define SERVO_PIN 33
#define RELAY_PIN 15  // Changed from pin 10 (not PWM capable) to pin 23
#define BUZZER_PIN 19

// Motor speed settings
const int SPEED_NORMAL = 255;  // (0 - 255)
const int SPEED_TURN = 100;    // Speed for turning
const int SPEED_MIN = 55;      // Minimum effective speed

// Servo object and settings
Servo myServo;
const int SERVO_CENTER = 90;
const int SERVO_LEFT = 0;
const int SERVO_RIGHT = 180;
int currentServoAngle = SERVO_CENTER;  // Track current servo position
int targetServoAngle = SERVO_CENTER;   // Target position for servo
const int SERVO_STEP = 2;              // Degrees per step for smooth movement
const int SERVO_DELAY = 20;            // Delay between steps (ms)

// PWM Channels
const int CH_ENA = 0;
const int CH_ENB = 1;
const int CH_BUZZER = 2;
const int PWM_RESOLUTION = 8;
const int PWM_FREQUENCY = 5000;

// Buzzer settings
const int FREQ_MIN = 1000;
const int FREQ_MAX = 1800;
const int FREQ_STEP = 10;
const int BUZZER_DELAY = 15;

// Timing variables
unsigned long lastCommandTime = 0;
const unsigned long COMMAND_TIMEOUT = 100; // Stop motors if no command for 100ms
const unsigned long DEBOUNCE_DELAY = 200;

// State variables
bool relayState = false;
bool isMoving = false;
bool alarmPlaying = false;

void setup() {
  // Initialize serial communication
  Serial.begin(115200);
  Serial.println("Initializing Robot Controller...");
  
  // Initialize motor pins
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  
  // Set initial states
  digitalWrite(RELAY_PIN, LOW);  // Relay off initially
  stopMotors(); // Ensure motors are stopped
  
  // Setup PWM channels with error checking
  if (!setupPWM()) {
    Serial.println("ERROR: PWM setup failed!");
    return;
  }
  
  // Initialize Bluetooth
  Serial.println("Starting Bluetooth...");
  Dabble.begin("RobotController");  // More descriptive name
  Serial.println("Bluetooth started - Ready to connect!");
  
  // Initialize servo
  if (!myServo.attach(SERVO_PIN)) {
    Serial.println("ERROR: Servo initialization failed!");
    return;
  }
  myServo.write(SERVO_CENTER);
  delay(500); // Allow servo to reach position
  
  Serial.println("Robot Controller initialized successfully!");
}

void loop() {
  // Process Bluetooth input
  Dabble.processInput();

    // Update servo position smoothly (always runs)
  updateServoPosition();

    // Update fire alarm if playing (non-blocking)
  if (alarmPlaying) {
    updateFireAlarm();
  }
  
  
  // Check connection status (reduce serial spam)
  static unsigned long lastStatusCheck = 0;
  if (millis() - lastStatusCheck > 5000) { // Check every 5 seconds
    if (Dabble.isAppConnected()) {
      Serial.println("App connected");
    } else {
      Serial.println("Waiting for connection...");
      stopMotors(); // Stop motors when disconnected
    }
    lastStatusCheck = millis();
  }
  
  // Process commands only if connected
  if (Dabble.isAppConnected()) {
    processGamepadInput();
  } else {
    stopMotors(); // Safety: stop if not connected
  }
  
  // Auto-stop motors if no command received recently
  checkCommandTimeout();
  
  delay(20); // Reduced delay for better responsiveness
}

bool setupPWM() {
  // Setup PWM for motors - Compatible with both old and new ESP32 core
  ledcAttach(ENA, PWM_FREQUENCY, PWM_RESOLUTION);
  ledcAttach(ENB, PWM_FREQUENCY, PWM_RESOLUTION);
  
  // Setup PWM for buzzer
  ledcAttach(BUZZER_PIN, 2000, PWM_RESOLUTION);
  
  Serial.println("PWM channels initialized");
  return true;
}

void processGamepadInput() {
  bool commandReceived = false;
  
  // Movement commands
  if (GamePad.isUpPressed()) {
    moveForward();
    commandReceived = true;
  } else if (GamePad.isDownPressed()) {
    moveBackward();
    commandReceived = true;
  } else if (GamePad.isLeftPressed()) {
    turnLeft();
    commandReceived = true;
  } else if (GamePad.isRightPressed()) {
    turnRight();
    commandReceived = true;
  } else {
    if (isMoving) {
      stopMotors();
    }
  }
  
  // Action buttons with debouncing
  static unsigned long lastButtonPress = 0;
  unsigned long currentTime = millis();
  
  if (currentTime - lastButtonPress > DEBOUNCE_DELAY) {
    if (GamePad.isCrossPressed()) {
      playFireAlarm();
      lastButtonPress = currentTime;
    }
    
    if (GamePad.isTrianglePressed()) {
      servoRight();
      lastButtonPress = currentTime;
    }
    
    if (GamePad.isCirclePressed()) {
      servoLeft();
      lastButtonPress = currentTime;
    }
    
    if (GamePad.isSquarePressed()) {
      toggleRelay();
      lastButtonPress = currentTime;
    }
  }
  
  // Update command timeout
  if (commandReceived) {
    lastCommandTime = millis();
  }
}

void checkCommandTimeout() {
  if (isMoving && (millis() - lastCommandTime > COMMAND_TIMEOUT)) {
    stopMotors();
    Serial.println("Command timeout - motors stopped");
  }
}

void moveForward() {
  ledcWrite(ENA, SPEED_NORMAL);
  ledcWrite(ENB, SPEED_NORMAL);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  isMoving = true;
}

void moveBackward() {
  ledcWrite(ENA, SPEED_NORMAL);
  ledcWrite(ENB, SPEED_NORMAL);
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  isMoving = true;
}

void turnRight() {
  // Differential steering - left motor slower
  ledcWrite(ENA, SPEED_NORMAL);    // Left motor slower
  ledcWrite(ENB, SPEED_NORMAL);  // Right motor normal
 digitalWrite(IN1, LOW);          // Left motor backward
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);          // Right motor forward
  digitalWrite(IN4, LOW);
  isMoving = true;
}

void turnLeft() {
  // Differential steering - right motor slower
  ledcWrite(ENA, SPEED_NORMAL);  // Left motor normal
  ledcWrite(ENB, SPEED_NORMAL);    // Right motor slower
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  isMoving = true;
}

void stopMotors() {
  ledcWrite(ENA, 0);
  ledcWrite(ENB, 0);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
  isMoving = false;
}

void playFireAlarm() {
  // Keep this function for compatibility but redirect to new system
  startFireAlarm();
}


void updateFireAlarm() {
  static unsigned long alarmStartTime = 0;
  static int currentFreq = FREQ_MIN;
  static bool rising = true;
  static unsigned long lastFreqUpdate = 0;
  static bool alarmInitialized = false;
  
  // Initialize alarm on first call
  if (!alarmInitialized) {
    alarmStartTime = millis();
    currentFreq = FREQ_MIN;
    rising = true;
    lastFreqUpdate = millis();
    alarmInitialized = true;
  }
  
  // Update frequency without blocking
  if (millis() - lastFreqUpdate >= BUZZER_DELAY) {
    if (rising) {
      currentFreq += FREQ_STEP;
      if (currentFreq >= FREQ_MAX) {
        rising = false;
      }
    } else {
      currentFreq -= FREQ_STEP;
      if (currentFreq <= FREQ_MIN) {
        // Alarm finished
        ledcWriteTone(BUZZER_PIN, 0);
        alarmPlaying = false;
        alarmInitialized = false;
        Serial.println("Fire alarm finished");
        return;
      }
    }
    
    ledcWriteTone(BUZZER_PIN, currentFreq);
    lastFreqUpdate = millis();
  }
}


void startFireAlarm() {
  Serial.println("Starting fire alarm sound");
  alarmPlaying = true;
}
void updateServoPosition() {
  static unsigned long lastServoUpdate = 0;
  
  if (millis() - lastServoUpdate >= SERVO_DELAY) {
    if (currentServoAngle != targetServoAngle) {
      // Move servo gradually towards target
      if (currentServoAngle < targetServoAngle) {
        currentServoAngle += SERVO_STEP;
        if (currentServoAngle > targetServoAngle) {
          currentServoAngle = targetServoAngle;
        }
      } else if (currentServoAngle > targetServoAngle) {
        currentServoAngle -= SERVO_STEP;
        if (currentServoAngle < targetServoAngle) {
          currentServoAngle = targetServoAngle;
        }
      }
      
      myServo.write(currentServoAngle);
      lastServoUpdate = millis();
    }
  }
}

void setServoTarget(int angle) {
  // Constrain angle to valid range
  angle = constrain(angle, 0, 180);
  targetServoAngle = angle;
  
  Serial.print("Servo target set to: ");
  Serial.print(angle);
  Serial.println(" degrees");
}

void servoRight() {
  Serial.println("Servo turning right slowly");
  setServoTarget(SERVO_RIGHT);
}

void servoLeft() {
  Serial.println("Servo turning left slowly");
  setServoTarget(SERVO_LEFT);
}

void servoCenter() {
  Serial.println("Servo centering slowly");
  setServoTarget(SERVO_CENTER);
}
void toggleRelay() {
  relayState = !relayState;
  digitalWrite(RELAY_PIN, relayState ? HIGH : LOW);
  
  Serial.print("Relay ");
  Serial.println(relayState ? "ON" : "OFF");
}

// Emergency stop function (can be called if needed)
void emergencyStop() {
  stopMotors();
  ledcWriteTone(BUZZER_PIN, 0); // Stop buzzer
  digitalWrite(RELAY_PIN, LOW); // Turn off relay
  Serial.println("EMERGENCY STOP ACTIVATED");
}