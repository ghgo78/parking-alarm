// 스마트 주차 경보기
//
// 입력: 초음파 센서(거리), 가변저항(경고 거리 설정 - ADC)
// 출력: 부저(삑삑 경보), LED(가까울수록 밝게 - PWM)
// PC:   9600bps로 거리를 보내고, PC에서 음소거 명령을 받음
#include <Arduino.h>

// ===== 핀 =====
#define TRIG_PIN    7
#define ECHO_PIN    8
#define POT_PIN     A0   // 가변저항 가운데 다리
#define LED_PIN     9    // PWM 핀 (220옴 저항 거쳐 LED)
#define BUZZER_PIN  12

// ===== 거리 기준 =====
const float STOP_CM = 10.0;   // 이보다 가까우면 계속 울림

float distanceCm = 999;       // 측정한 거리
int   warnCm = 30;            // 경고 시작 거리 (가변저항으로 20~60cm)
bool  muted = false;          // PC에서 음소거하면 true

unsigned long lastMeasure = 0;
unsigned long lastSend = 0;
unsigned long lastBeep = 0;

// ---------------- 초음파 거리 측정 ----------------
float measureDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000UL);
  if (duration == 0) return 999;        // 측정 실패 = 아주 먼 것으로 처리
  return duration * 0.0343 / 2.0;       // 음속 343m/s, 왕복이라 /2
}

// ---------------- 부저 + LED ----------------
void updateAlarm() {
  // 1) 경고 거리보다 멀면: 조용, LED 끔
  if (distanceCm >= warnCm) {
    noTone(BUZZER_PIN);
    analogWrite(LED_PIN, 0);
    return;
  }

  // 2) LED 밝기: 가까울수록 밝게 (PWM 0~255)
  int brightness = map((long)distanceCm, (long)STOP_CM, warnCm, 255, 20);
  analogWrite(LED_PIN, constrain(brightness, 20, 255));

  if (muted) {                          // 음소거면 LED만 켜고 소리는 안 냄
    noTone(BUZZER_PIN);
    return;
  }

  // 3) 10cm 미만이면 계속 울림
  if (distanceCm < STOP_CM) {
    tone(BUZZER_PIN, 2000);
    return;
  }

  // 4) 10cm~경고 거리: 가까울수록 빨리 삑삑
  unsigned long period = map((long)distanceCm, (long)STOP_CM, warnCm, 150, 800);
  unsigned long now = millis();
  if (now - lastBeep >= period) lastBeep = now;      // 새 삑 시작
  if (now - lastBeep < 60) tone(BUZZER_PIN, 2000);    // 60ms 동안 소리
  else                     noTone(BUZZER_PIN);
}

// ---------------- PC 명령 받기 ----------------
// 명령: PING / MUTE,ON / MUTE,OFF  (끝은 줄바꿈)
// 응답: OK,... 또는 ERR,...
void checkSerial() {
  if (!Serial.available()) return;

  String cmd = Serial.readStringUntil('\n');
  cmd.trim();          // 앞뒤 공백, \r 제거
  cmd.toUpperCase();   // 소문자로 와도 받아 줌
  if (cmd.length() == 0) return;

  if (cmd == "PING") {
    Serial.println("OK,PONG");
  } else if (cmd == "MUTE,ON") {
    muted = true;
    Serial.println("OK,MUTE");
  } else if (cmd == "MUTE,OFF") {
    muted = false;
    Serial.println("OK,MUTE");
  } else {
    Serial.println("ERR,UNKNOWN");
  }
}

void setup() {
  Serial.begin(9600);
  Serial.setTimeout(50);   // readStringUntil이 오래 기다리지 않게
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
}

void loop() {
  unsigned long now = millis();

  // 60ms마다 거리와 가변저항 읽기
  if (now - lastMeasure >= 60) {
    lastMeasure = now;
    distanceCm = measureDistance();
    int pot = analogRead(POT_PIN);              // ADC 0~1023
    warnCm = map(pot, 0, 1023, 20, 60);         // 20~60cm로 바꿈
  }

  updateAlarm();
  checkSerial();

  // 200ms마다 PC로 상태 보내기: D,거리,경고거리,음소거
  if (now - lastSend >= 200) {
    lastSend = now;
    Serial.print("D,");
    Serial.print(distanceCm, 1);
    Serial.print(",");
    Serial.print(warnCm);
    Serial.print(",");
    Serial.println(muted ? 1 : 0);
  }
}
