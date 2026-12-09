//CPE 301_Final Project_Automated Freshwater Aquarium Controller
//Author: Jessi Wilfong_Team 10

#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal.h>
#include <DHT.h>

#define DHTPIN  A1
#define DHTTYPE DHT11
#define BUZZER  A2

LiquidCrystal lcd(12, 11, 5, 6, 7, 8);
RTC_DS1307 rtc;
DHT dht(DHTPIN, DHTTYPE);

// >>> CHANGE FEED TIME HERE <<<
const int FEED_HOUR = 12;
const int FEED_MIN  = 0;

const float TEMP_SET   = 23.9; //In Fahrenheit it is 75.02
const float HOT_LIMIT  = 28.9; //In Fahrenheit it is 84.02
const float COLD_LIMIT = 18.9; //In Fahrenheit it is 66.02

enum State { ST_OFF, ST_IDLE, ST_HOT, ST_COLD, ST_ERROR };
volatile State state = ST_OFF;

volatile bool startPressedFlag = false;
volatile unsigned long lastStartMs = 0;

#define LED_G_ON()   (PORTH |=  (1 << PH6))
#define LED_G_OFF()  (PORTH &= ~(1 << PH6))
#define LED_R_ON()   (PORTB |=  (1 << PB4))
#define LED_R_OFF()  (PORTB &= ~(1 << PB4))
#define LED_B_ON()   (PORTB |=  (1 << PB7))
#define LED_B_OFF()  (PORTB &= ~(1 << PB7))
#define LED_W_ON()   (PORTG |=  (1 << PG5))
#define LED_W_OFF()  (PORTG &= ~(1 << PG5))

#define BTN_START_READ (PINE & (1 << PE4))
#define BTN_RESET_READ (PINE & (1 << PE5))
#define BTN_OFF_READ   (PINA & (1 << PA0))

//Time to show when the time is logged to the monitor
// >>> The LOG_INTERVAL was changed to 2000UL for the video/tests <<<
unsigned long lastLogMs = 0;
const unsigned long LOG_INTERVAL = 60000UL;
unsigned long lastFeedCheckMs = 0;
const unsigned long FEED_CHECK_INTERVAL = 2000UL;

bool feedAlarmActive = false;
bool feedAlarmDoneToday = false;
unsigned long feedAlarmStartMs = 0;
const unsigned long FEED_ALARM_MAX = 30000UL;

void startISR() {
  unsigned long now = millis();
  if (now - lastStartMs < 250) return;
  lastStartMs = now;
  startPressedFlag = true;
}

void txChar(char c) {
  while (!(UCSR0A & (1 << UDRE0)));
  UDR0 = c;
}

void txStr(const char* s) {
  while (*s) txChar(*s++);
}

void txUInt(unsigned long v) {
  char b[12];
  int i = 0;
  if (v == 0) { txChar('0'); return; }
  while (v > 0 && i < 11) { b[i++] = '0' + (v % 10); v /= 10; }
  while (i > 0) txChar(b[--i]);
}

void txPad2(int v) {
  if (v < 10) txChar('0');
  txUInt(v);
}

void txFloat1(float f) {
  if (f < 0) { txChar('-'); f = -f; }
  int whole = (int)f;
  int tenth = (int)((f - whole) * 10.0 + 0.5);
  if (tenth >= 10) { whole++; tenth = 0; }
  txUInt(whole);
  txChar('.');
  txChar('0' + tenth);
}

void ledsOff() {
  LED_G_OFF(); LED_R_OFF(); LED_B_OFF(); LED_W_OFF();
}

void showState() {
  ledsOff();
  lcd.clear();
  switch (state) {
    case ST_OFF:
      lcd.print("OFF");
      break;
    case ST_IDLE:
      LED_G_ON();
      lcd.print("IDLE");
      break;
    case ST_HOT:
      LED_R_ON();
      lcd.print("ACTIVE: HOT");
      break;
    case ST_COLD:
      LED_B_ON();
      lcd.print("ACTIVE: COLD");
      break;
    case ST_ERROR:
      LED_W_ON();
      lcd.print("ERROR: Sensor");
      break;
  }
}

void logLine(const char* tag, float tempC, float tempF) {
  DateTime now = rtc.now();
  txUInt(now.year()); txChar('-');
  txPad2(now.month()); txChar('-');
  txPad2(now.day()); txChar(' ');
  txPad2(now.hour()); txChar(':');
  txPad2(now.minute()); txChar(':');
  txPad2(now.second());
  txStr("  ");
  txStr(tag);
  txStr("  ");
  txFloat1(tempC);
  txChar('C'); txChar('/');
  txFloat1(tempF);
  txChar('F');
  txChar('\r'); txChar('\n');
}

void enterState(State s) {
  state = s;
  showState();
  if (s == ST_ERROR) {
    noTone(BUZZER);
    feedAlarmActive = false;
  }
}

void adcInit() {
  ADMUX  = (1 << REFS0);
  ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
}

int adcRead(uint8_t ch) {
  ADMUX = (1 << REFS0) | (ch & 0x07);
  ADCSRA |= (1 << ADSC);
  while (ADCSRA & (1 << ADSC));
  int lo = ADCL;
  int hi = ADCH;
  return (hi << 8) | lo;
}

void setup() {
  DDRH |= (1 << PH6);
  DDRB |= (1 << PB4) | (1 << PB7);
  DDRG |= (1 << PG5);

  DDRE &= ~((1 << PE4) | (1 << PE5));
  PORTE |= (1 << PE4) | (1 << PE5);
  DDRA &= ~(1 << PA0);
  PORTA |= (1 << PA0);

  DDRF |= (1 << PF2);
  PORTF &= ~(1 << PF2);

  attachInterrupt(0, startISR, FALLING);

  UCSR0A |= (1 << U2X0);
  UBRR0 = 16;
  UCSR0B = (1 << TXEN0);
  UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);

  adcInit();
  dht.begin();
  lcd.begin(16, 2);
  lcd.clear();

  if (!rtc.begin()) {
    txStr("RTC NOT FOUND\r\n");
    lcd.clear();
    lcd.print("RTC NOT FOUND");
    while (1);
  }
  if (!rtc.isrunning()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  txStr("Automated Freshwater Aquarium\r\n");

  enterState(ST_OFF);
  lastLogMs = millis();
  lastFeedCheckMs = millis();
}

void loop() {
  unsigned long nowMs = millis();

  static unsigned long lastDhtMs = 0;
  static float tempC = 0.0;
  static float tempF = 0.0;
  static bool dhtOK = true;
  static int badCount = 0;

  if (nowMs - lastDhtMs >= 2500) {
    lastDhtMs = nowMs;
    float t = dht.readTemperature();
    bool badRead = isnan(t) || t < -10.0 || t > 60.0;
    if (badRead) {
      badCount++;
      if (badCount >= 2) dhtOK = false;
    } else {
      tempC = t;
      tempF = t * 9.0 / 5.0 + 32.0;
      dhtOK = true;
      badCount = 0;
    }
  }

  int potRaw = adcRead(0);
  float simC = 5.0 + (potRaw * 35.0 / 1023.0);

  if (startPressedFlag) {
    startPressedFlag = false;
    if (state == ST_OFF) {
      enterState(ST_IDLE);
    } else if (feedAlarmActive) {
      noTone(BUZZER);
      feedAlarmActive = false;
    }
  }

  static bool lastR = true, lastO = true;
  bool rNow = (BTN_RESET_READ != 0);
  bool oNow = (BTN_OFF_READ != 0);

  if (lastR && !rNow) {
    if (state == ST_ERROR || state == ST_HOT || state == ST_COLD) {
      enterState(ST_IDLE);
    }
  }
  if (lastO && !oNow) {
    noTone(BUZZER);
    feedAlarmActive = false;
    enterState(ST_OFF);
  }
  lastR = rNow;
  lastO = oNow;

  if (state != ST_OFF && state != ST_ERROR &&
      nowMs - lastFeedCheckMs >= FEED_CHECK_INTERVAL) {
    lastFeedCheckMs = nowMs;
    DateTime n = rtc.now();
    if (n.hour() == FEED_HOUR && n.minute() == FEED_MIN && !feedAlarmDoneToday) {
      feedAlarmActive = true;
      feedAlarmDoneToday = true;
      feedAlarmStartMs = nowMs;
      logLine("FEED", tempC, tempF);
      txStr(">>> FEEDING ALARM ON <<<\r\n");
    }
    if (n.hour() != FEED_HOUR) feedAlarmDoneToday = false;
  }

  if (feedAlarmActive) {
    tone(BUZZER, 1500);
    if (nowMs - feedAlarmStartMs > FEED_ALARM_MAX) {
      noTone(BUZZER);
      feedAlarmActive = false;
    }
  }

  if (state == ST_IDLE || state == ST_HOT || state == ST_COLD) {
    if (!dhtOK) {
      enterState(ST_ERROR);
    } else if (simC > HOT_LIMIT && state != ST_HOT) {
      enterState(ST_HOT);
    } else if (simC < COLD_LIMIT && state != ST_COLD) {
      enterState(ST_COLD);
    } else if (simC >= COLD_LIMIT && simC <= HOT_LIMIT && state != ST_IDLE) {
      enterState(ST_IDLE);
    }
  }

  if (state != ST_OFF && nowMs - lastLogMs >= LOG_INTERVAL) {
    lastLogMs = nowMs;
    const char* tag =
      state == ST_IDLE ? "IDLE" :
      state == ST_HOT  ? "HOT"  :
      state == ST_COLD ? "COLD" : "ERROR";
    logLine(tag, tempC, tempF);
  }

  static unsigned long lastLcdMs = 0;
  if (nowMs - lastLcdMs >= 500) {
    lastLcdMs = nowMs;
    lcd.setCursor(0, 1);
    lcd.print("P:");
    lcd.print(simC, 1);
    lcd.print(" T:");
    if (dhtOK) lcd.print(tempC, 1); else lcd.print("!!");
    lcd.print("   ");
  }
}
