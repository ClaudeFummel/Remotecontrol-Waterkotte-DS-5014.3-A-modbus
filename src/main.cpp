// Fernsteuerung fuer Waterkotte DS 5014.3 A (Regler WPCU.C) mit ESP32 D1 mini + RS232-Modul, siehe README.md
// Geschrieben wird nur in writeTemp() (1089, 1121, 1377, 1809) writeTime() (Warmwasserzeiten 1745, 1761)
// und writeFlag() (Abschaltung Heizen 1009 und Warmwasser 1729).
//
// Verkabelung: Violett VCC -> IO21, Grau -> IO17 (Empfang), Weiss -> IO16 (Senden), Schwarz GND -> GND neben IO16 (nicht RST)
// Bedienung:   http://waterkotte-esp.local  (oder IP-Adresse)
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h>
#include "history.h"
#include "page.h"
#include "registers.h"
#include <driver/gpio.h>
#include <driver/uart.h>

constexpr char HOST[] = "waterkotte-esp";
constexpr char VERSION[] = "0.11";
constexpr int PIN_POWER = 21;
constexpr uint8_t SLAVE = 1;
constexpr uint32_t BAUD = 9600;
constexpr int SAFE_MODE_BOOTS = 4;  // so viele Fehlstarts, dann laufen nur noch WLAN und OTA

int pinRx = 17;  // per Schleifentest bestaetigt
int pinTx = 16;
bool safeMode = false;
bool bootCounterCleared = false;
WebServer server(80);
Preferences prefs;

uint16_t crc16(const uint8_t *d, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) {
    c ^= *d++;
    for (int i = 0; i < 8; i++) c = (c & 1) ? (c >> 1) ^ 0xA001 : c >> 1;
  }
  return c;
}

String hexText(const uint8_t *d, size_t n) {
  String s;
  char b[4];
  for (size_t i = 0; i < n; i++) {
    snprintf(b, sizeof(b), "%02X ", d[i]);
    s += b;
  }
  return n ? s : String("(nichts)");
}

void openPort(uint32_t baud = BAUD, uint32_t config = SERIAL_8N1) {
  Serial2.end();
  Serial2.setRxBufferSize(512);
  Serial2.begin(baud, config, pinRx, pinTx);
  delay(50);
}

// Sucht ein Bytemuster, -1 wenn nicht enthalten.
int findBytes(const uint8_t *d, size_t n, const uint8_t *pat, size_t m) {
  for (size_t i = 0; i + m <= n; i++)
    if (!memcmp(d + i, pat, m)) return i;
  return -1;
}

// Sucht den Anfang einer gueltigen Modbus-Antwort und ueberspringt Stoerbytes davor.
int findFrame(const uint8_t *d, size_t n) {
  for (size_t i = 0; i + 5 <= n; i++)
    if (d[i] == SLAVE && crc16(d + i, n - i - 2) == (uint16_t)(d[n - 2] | d[n - 1] << 8)) return i;
  return -1;
}

// Sucht eine vollstaendige Datenantwort mit count Registern, auch wenn danach noch ein Telegramm folgt.
int findData(const uint8_t *d, size_t n, uint8_t fc, uint16_t count) {
  size_t len = 5 + 2 * count;
  for (size_t i = 0; i + len <= n; i++)
    if (d[i] == SLAVE && d[i + 1] == fc && d[i + 2] == 2 * count &&
        crc16(d + i, len - 2) == (uint16_t)(d[i + len - 2] | d[i + len - 1] << 8)) return i;
  return -1;
}

// Sendet Daten und sammelt die Antwort, bis nach mindestens 5 Bytes 50 ms Ruhe ist.
// Einzelne Stoerbytes beenden das Lauschen nicht, sonst ginge die echte Antwort verloren.
size_t transfer(const uint8_t *tx, size_t n, uint8_t *rx, size_t max, uint32_t wait = 1000, uint32_t tail = 100) {
  while (Serial2.available()) Serial2.read();
  Serial2.write(tx, n);
  Serial2.flush();
  size_t got = 0;
  uint32_t last = millis();
  while (got < max && millis() - last < (got >= 5 ? tail : wait)) {
    if (Serial2.available()) {
      rx[got++] = Serial2.read();
      last = millis();
    } else {
      delay(1);
    }
  }
  return got;
}

// Wie transfer, haelt aber waehrend der Antwort die eigene Sendeleitung auf "Space".
// Grund: Die Antwort des Reglers koppelt elektrisch auf seinen eigenen Eingang ueber. Er liest sie als neue
// Anfrage und beantwortet danach diesen Rest statt der echten Anfrage. Mit Space kommt das Echo nicht durch.
size_t transferNoEcho(const uint8_t *tx, size_t n, uint8_t *rx, size_t max, uint8_t fc, uint16_t count) {
  while (Serial2.available()) Serial2.read();
  Serial2.write(tx, n);
  Serial2.flush();
  uart_set_line_inverse(UART_NUM_2, UART_SIGNAL_TXD_INV);
  size_t got = 0;
  uint32_t begin = millis(), last = begin;
  while (got < max && (got ? millis() - last < 20 : millis() - begin < 250)) {
    if (Serial2.available()) {
      rx[got++] = Serial2.read();
      last = millis();
      if (findData(rx, got, fc, count) >= 0) break;
    }
  }
  delay(8);
  uart_set_line_inverse(UART_NUM_2, UART_SIGNAL_INV_DISABLE);
  return got;
}

String loopTest() {
  const uint8_t msg[] = {0x55, 0xAA, 0x12, 0x34, 0xF0, 0x0F};
  uint8_t rx[32];
  size_t n = transfer(msg, sizeof(msg), rx, sizeof(rx));
  String s = "Schleifentest (Heizung ab, Pin 2 und 3 am Adapter verbunden)\n";
  s += "gesendet:  " + hexText(msg, sizeof(msg)) + "\nempfangen: " + hexText(rx, n) + "\n";
  if (findBytes(rx, n, msg, sizeof(msg)) >= 0) s += "OK: ESP32 und Adapter funktionieren.\n";
  else if (n < 3) s += "NICHTS Brauchbares empfangen: LED D1 an? Bruecke 2-3 drin? Sonst RX/TX tauschen und nochmal.\n";
  else s += "FALSCHE Daten: Wackelkontakt, Versorgung oder GND pruefen.\n";
  return s;
}

// Liest Register. Ergebnis in regs, Protokolltext in log. true nur bei gueltigen Daten.
bool readRegs(uint8_t fc, uint16_t reg, uint16_t count, uint16_t *regs, String &log, bool &alive) {
  alive = false;
  if ((fc != 3 && fc != 4) || count < 1 || count > 125) {
    log += "Ungueltige Abfrage.\n";
    return false;
  }
  uint8_t req[8] = {SLAVE, fc, (uint8_t)(reg >> 8), (uint8_t)reg, (uint8_t)(count >> 8), (uint8_t)count};
  uint16_t c = crc16(req, 6);
  req[6] = c & 0xFF;
  req[7] = c >> 8;
  static uint8_t rx[300];
  size_t n = transferNoEcho(req, sizeof(req), rx, sizeof(rx), fc, count);
  int start = findFrame(rx, n);
  log += "  Anfrage: " + hexText(req, sizeof(req)) + "\n  Antwort: " + hexText(rx, n) + "\n";
  if (n < 3) {
    log += n ? "  Keine Antwort (nur Stoerbytes).\n" : "  Keine Antwort.\n";
    return false;
  }
  if (findBytes(rx, n, req, sizeof(req)) >= 0 && n < sizeof(req) + 5) {
    log += "  Nur das eigene Echo: Bruecke 2-3 steckt noch.\n";
    return false;
  }
  int data = findData(rx, n, fc, count);
  if (data >= 0) {
    alive = true;
    for (uint16_t i = 0; i < count; i++) regs[i] = rx[data + 3 + 2 * i] << 8 | rx[data + 4 + 2 * i];
    return true;
  }
  if (start < 0) {
    log += "  Daten kommen an, aber Pruefsumme falsch (Stoerung oder anderes Protokoll).\n";
    return false;
  }
  if (rx[start + 1] & 0x80) {
    alive = true;
    log += "  Regler meldet Modbus-Fehler " + String(rx[start + 2]) + ". Verbindung steht, Register passt nicht.\n";
  } else {
    log += "  Unerwartete Antwort.\n";
  }
  return false;
}

// Float in zwei Registern, niederwertiges Wort zuerst
float toFloat(uint16_t lo, uint16_t hi) {
  uint32_t bits = (uint32_t)hi << 16 | lo;
  float f;
  memcpy(&f, &bits, 4);
  return f;
}

String decode(char type, const uint16_t *r) {
  char b[24];
  if (strchr("ncjo", type)) return String(r[0] & 0xFF);  // 8-Bit-Werte, oberes Byte ist bedeutungslos
  if (type == 'f') return String(toFloat(r[0], r[1]), 2);
  if (type == 't') snprintf(b, sizeof(b), "%02d:%02d", r[0] >> 8, r[0] & 0xFF);
  else if (type == 'd') snprintf(b, sizeof(b), "%02d.%02d.%04d %02d:%02d:%02d", r[3], r[4] + 1, r[5] + 1900, r[2], r[1], r[0]);
  else if (type == 'l') return String((int32_t)((uint32_t)r[1] << 16 | r[0]));
  else if (type == 's') {
    for (int i = 0; i < 8; i++) {
      b[2 * i] = r[i] & 0xFF;
      b[2 * i + 1] = r[i] >> 8;
    }
    b[16] = 0;
  } else return String(r[0]);
  return b;
}

constexpr size_t TOTAL = sizeof(VALUES) / sizeof(VALUES[0]);
struct Reading { uint16_t r[13]; uint32_t at; };
Reading readings[TOTAL];
uint32_t polls = 0, hits = 0, lastHit = 0;

uint16_t regCount(char type) { return type == 'f' || type == 'l' ? 2 : type == 'd' ? 13 : type == 's' ? 8 : 1; }

// Laufende Abfrage: abwechselnd ein haeufiger und ein seltener Wert, Fehlversuche werden wiederholt.
void poll() {
  static uint32_t next = 0;
  static size_t quick = 0, slow = QUICK, tries = 0, fails = 0;
  static bool slowTurn = false;
  if ((int32_t)(millis() - next) < 0) return;
  size_t k = slowTurn ? slow : quick;
  const Value &v = VALUES[k];
  uint16_t count = regCount(v.type);
  uint8_t req[8] = {SLAVE, 3, (uint8_t)(v.reg >> 8), (uint8_t)v.reg, 0, (uint8_t)count};
  uint16_t c = crc16(req, 6);
  req[6] = c & 0xFF;
  req[7] = c >> 8;
  static uint8_t rx[64];
  size_t n = transferNoEcho(req, sizeof(req), rx, sizeof(rx), 3, count);
  int data = findData(rx, n, 3, count);
  polls++;
  if (data >= 0) {
    hits++;
    fails = 0;
    for (uint16_t i = 0; i < count; i++) readings[k].r[i] = rx[data + 3 + 2 * i] << 8 | rx[data + 4 + 2 * i];
    readings[k].at = lastHit = millis();
  } else {
    fails++;
  }
  if (data >= 0 || ++tries >= 6) {
    tries = 0;
    if (slowTurn) slow = slow + 1 < TOTAL ? slow + 1 : QUICK;
    else quick = (quick + 1) % QUICK;
    slowTurn = !slowTurn;
  }
  next = millis() + (data >= 0 ? 120 : fails < 4 ? 400 : 2500);
}

String quoted(String v) {
  for (size_t i = 0; i < v.length(); i++)
    if (v[i] < 32 || v[i] > 126 || v[i] == '"' || v[i] == '\\') v[i] = ' ';
  return "\"" + v + "\"";
}

// "Register":Wert, mit ages = true "Register":[Wert, Alter in Sekunden]
String jsonValues(bool ages) {
  String s = "{";
  s.reserve(5000);
  for (size_t k = 0; k < TOTAL; k++) {
    if (!readings[k].at) continue;
    char t = VALUES[k].type;
    if (t == 'f' && !isfinite(toFloat(readings[k].r[0], readings[k].r[1]))) continue;
    String v = decode(t, readings[k].r);
    if (t == 't' || t == 'd' || t == 's') v = quoted(v);
    if (s.length() > 1) s += ",";
    s += "\"" + String(VALUES[k].reg) + "\":";
    s += ages ? "[" + v + "," + (millis() - readings[k].at) / 1000 + "]" : v;
  }
  return s + "}";
}

String metaJson() {
  String s = "{\"groups\":[";
  s.reserve(11000);
  for (const char *g : GROUPS) s += (s.endsWith("[") ? "\"" : ",\"") + String(g) + "\"";
  s += "],\"values\":[";
  for (size_t k = 0; k < TOTAL; k++) {
    const Value &v = VALUES[k];
    s += (k ? ",[" : "[") + String(v.reg) + "," + v.group + ",\"" + v.name + "\",\"" + v.unit + "\",\"" + v.type + "\"]";
  }
  return s + "]}";
}

String quietCheck() {
  // Danach muss Ruhe sein. Kommt noch etwas, haelt der Regler sein Echo fuer Befehle: Leitung sperren.
  uint8_t extra[32];
  size_t e = 0;
  uint32_t t = millis();
  while (millis() - t < 400 && !e)
    while (Serial2.available() && e < sizeof(extra)) extra[e++] = Serial2.read();
  if (e) {
    uart_set_line_inverse(UART_NUM_2, UART_SIGNAL_TXD_INV);
    delay(1500);
    uart_set_line_inverse(UART_NUM_2, UART_SIGNAL_INV_DISABLE);
  }
  return hexText(extra, e);
}

// Zuletzt bekannter Grundwert (1089). Steht im Regler etwas anderes, hat ihn jemand am Display verstellt.
float knownBase = NAN, autoPending = NAN, seenBase = NAN;

void setKnown(float f) {
  if (f != knownBase) prefs.putFloat("known", f);
  knownBase = f;
  autoPending = seenBase = NAN;
}

// Temperatur einstellen: 1089 = Heizkurve, Ruecklauf am Einsatzpunkt; 1809 = Warmwasser Soll. Sonst nichts.
// Beide Registerhaelften gehen mit Funktion 16 in einem Zug raus, genau einmal, ohne Wiederholung.
String writeTemp(uint16_t reg, float f, int &code) {
  static uint32_t lastWrite = 0;
  code = 400;
  if (reg != 1089 && reg != 1809 && reg != 1377 && reg != 1121) return "Dieser Wert ist gesperrt.";
  if (reg == 1121 && f != 0 && f != 25) return "Steigung: nur 0 oder 25.";
  float lo = reg == 1089 ? 20 : reg == 1809 ? 45 : 0, hi = reg == 1089 ? 32.5f : reg == 1377 ? 3 : reg == 1121 ? 25 : 55;
  if (!(f >= lo && f <= hi) || f * 2 != floorf(f * 2))
    return "Erlaubt sind " + String(lo, 1) + " bis " + String(hi, 1) + " in Schritten von 0,5.";
  code = 429;
  if (lastWrite && millis() - lastWrite < 5000) return "Bitte kurz warten.";
  uint16_t r[2];
  bool alive, known = false;
  String log;
  for (int i = 0; i < 4 && !known; i++) known = readRegs(3, reg, 2, r, log, alive);
  code = 502;
  if (!known) return "Heizung antwortet nicht, nichts geändert.";
  code = 200;
  float before = toFloat(r[0], r[1]);
  if (before == f) {
    if (reg == 1089) setKnown(f);
    return "War schon so eingestellt.";
  }
  if (reg == 1089 && eventWhy == BY_AUTO) {
    code = 409;
    if (before != knownBase) return "Am Display verstellt, Automatik wartet.";
    autoPending = f;  // kommt keine Bestaetigung, ist dieser Wert trotzdem von uns
  }
  lastWrite = millis();
  uint32_t u;
  memcpy(&u, &f, 4);
  uint8_t req[13] = {SLAVE, 16, (uint8_t)(reg >> 8), (uint8_t)reg, 0, 2, 4, (uint8_t)(u >> 8), (uint8_t)u, (uint8_t)(u >> 24), (uint8_t)(u >> 16)};
  uint16_t c = crc16(req, 11);
  req[11] = c & 0xFF;
  req[12] = c >> 8;
  uint8_t rx[32];
  transferNoEcho(req, sizeof(req), rx, sizeof(rx), 16, 2);
  quietCheck();
  for (int i = 0; i < 4; i++) {
    delay(150);
    if (!readRegs(3, reg, 2, r, log, alive)) continue;
    for (size_t k = 0; k < TOTAL; k++)
      if (VALUES[k].reg == reg) {
        memcpy(readings[k].r, r, 4);
        readings[k].at = millis();
      }
    if (toFloat(r[0], r[1]) == f) {
      if (reg == 1089) setKnown(f);
      logEvent(reg, lroundf(before * 100), lroundf(f * 100), true);
      return "Übernommen.";
    }
    break;
  }
  logEvent(reg, lroundf(before * 100), lroundf(f * 100), false);
  code = 502;
  return "Nicht bestätigt, bitte Wert prüfen.";
}

// "Jetzt heizen": Das Warmwasser-Zeitfenster gilt fuer 30 Minuten ab jetzt, danach kommen die alten Zeiten zurueck.
// Die alten Zeiten liegen VOR dem ersten Schreiben im Flash, ein Stromausfall aendert also nichts am Zuruecksetzen.
#ifdef BOOST_TEST  // Probelauf mit den Zeiten des abgeschalteten Schwimmbeckens
constexpr uint16_t BOOST_BEGIN = 1985, BOOST_END = 2001;
constexpr int BOOST_MINUTES = 2;
#else
constexpr uint16_t BOOST_BEGIN = 1745, BOOST_END = 1761;
constexpr int BOOST_MINUTES = 30;
#endif
struct Boost {
  uint32_t until;  // Unix-Zeit, 0 = nicht aktiv
  uint16_t oldBegin, oldEnd, newBegin, newEnd;
  int16_t target;  // Hundertstel Grad, bei Erreichen vorzeitig beenden, 0 = nur nach Zeit
} boost = {};
bool boostStop = false;
const Reading *reading(uint16_t reg);
bool boostCancelled = false, boostReached = false;
uint8_t cancelledByClaude = 0;

// Abschalten: [0] Heizen, [1] Warmwasser. Zwei Gruende getrennt gemerkt, damit das Ende der Notstrom-Sperre
// nichts einschaltet, was der Benutzer ausgeschaltet hat. Aus ist, was von Hand aus ODER gesperrt ist.
#ifdef BOOST_TEST  // Probelauf mit den Schaltern des abgeschalteten Schwimmbeckens und der Kuehlung
constexpr uint16_t OFF_REG[2] = {1969, 1457};
#else
constexpr uint16_t OFF_REG[2] = {1009, 1729};
#endif
struct Power {
  uint8_t hand[2], lock[2];
  uint8_t applied[2];  // zuletzt bestaetigter Stand im Regler, 1 = aus
  uint32_t until;      // Ende der Sperre als Unix-Zeit, 0 = ohne Ende
} power = {};
bool powerKnown = false;
uint8_t powerWhy = 0, powerWho = 0;
bool isOff(int i) { return power.hand[i] || power.lock[i]; }

void saveBoost() { prefs.putBytes("boost", &boost, sizeof(boost)); }

bool readOne(uint16_t reg, uint16_t count, uint16_t *r) {
  bool alive;
  String log;
  for (int i = 0; i < 4; i++) {
    if (readRegs(3, reg, count, r, log, alive)) return true;
    delay(150);
  }
  return false;
}

bool validTime(uint16_t t) { return t >> 8 < 24 && (t & 0xFF) < 60; }

// Schreibt eine Uhrzeit hoechstens einmal und liest sie zurueck.
bool writeTime(uint16_t reg, uint16_t value) {
  uint16_t r;
  if ((reg != BOOST_BEGIN && reg != BOOST_END) || !validTime(value) || !readOne(reg, 1, &r)) return false;
  if (r != value) {
    uint16_t before = r;
    uint8_t req[8] = {SLAVE, 6, (uint8_t)(reg >> 8), (uint8_t)reg, (uint8_t)(value >> 8), (uint8_t)value};
    uint16_t c = crc16(req, 6);
    req[6] = c & 0xFF;
    req[7] = c >> 8;
    uint8_t rx[32];
    transferNoEcho(req, sizeof(req), rx, sizeof(rx), 6, 1);
    quietCheck();
    delay(150);
    bool answered = readOne(reg, 1, &r);
    logEvent(reg, before, value, answered && r == value);
    if (!answered) return false;
  }
  for (size_t k = 0; k < TOTAL; k++)
    if (VALUES[k].reg == reg) {
      readings[k].r[0] = r;
      readings[k].at = millis();
    }
  return r == value;
}

String startBoost(int length, int16_t target, int &code) {
  code = 409;
  if (boost.until) return "Läuft bereits.";
  if (isOff(1)) return "Warmwasser ist abgeschaltet.";
  code = 503;
  uint32_t now = time(nullptr);
  if (now < 1700000000UL) return "Uhrzeit noch unbekannt, bitte gleich nochmal.";
  code = 502;
  uint16_t clock[13], b, e;
  if (!readOne(1, 13, clock) || !readOne(BOOST_BEGIN, 1, &b) || !readOne(BOOST_END, 1, &e) || !validTime(b) || !validTime(e))
    return "Heizung antwortet nicht, nichts geändert.";
  auto minutes = [](uint16_t t) { return (t >> 8) * 60 + (t & 0xFF); };
  auto packed = [](int m) { return (uint16_t)(m / 60 << 8 | m % 60); };
  int m = clock[2] * 60 + clock[1];  // Uhr der Heizung, nicht des ESP32
  if (m >= 1438) return "Kurz vor Mitternacht geht es nicht, bitte in ein paar Minuten nochmal.";
  code = 409;
  if (m >= minutes(b) && m + length <= minutes(e)) return "Warmwasser ist nach Zeitplan schon freigegeben.";
  int end = min(m + length, 1439);  // nicht ueber Mitternacht, das Verhalten der Anlage ist dort unbekannt
  boost = {now + (end - m) * 60, b, e, packed(m), packed(end), target};
  boostStop = boostCancelled = boostReached = false;
  saveBoost();
  code = 502;
  if (writeTime(BOOST_BEGIN, boost.newBegin) && writeTime(BOOST_END, boost.newEnd)) {
    code = 200;
    return "Warmwasser ist für " + String(end - m) + " Minuten freigegeben.";
  }
  boostStop = true;
  return "Nicht bestätigt, die alten Zeiten werden wiederhergestellt.";
}

// Stellt die alten Zeiten wieder her, sobald die Zeit um ist, abgebrochen wurde oder nach dem Start keine Uhrzeit kommt.
void boostTick() {
  static uint32_t next = 0;
  static int tries = 0;
  if (!boost.until || (int32_t)(millis() - next) < 0) return;
  uint32_t now = time(nullptr);
  bool known = now > 1700000000UL;
  if (!boostStop && (known ? now < boost.until && boost.until - now <= 3600 : millis() < 300000)) return;
  // Nur zuruecksetzen, was noch von uns stammt. Wurde am Display etwas anderes eingestellt, bleibt es so.
  eventWhy = boostCancelled || isOff(1) ? BY_CANCEL : boostReached ? BY_REACHED : BY_EXPIRY;
  eventClaude = boostCancelled ? cancelledByClaude : 0;
  auto undo = [](uint16_t reg, uint16_t ours, uint16_t old) {
    uint16_t r;
    if (!readOne(reg, 1, &r)) return false;
    return r != ours || writeTime(reg, old);
  };
  bool a = undo(BOOST_BEGIN, boost.newBegin, boost.oldBegin), b = undo(BOOST_END, boost.newEnd, boost.oldEnd);
  if (a && b) {
    boost = {};
    boostStop = boostCancelled = boostReached = false;
    tries = 0;
    saveBoost();
    return;
  }
  next = millis() + (++tries < 10 ? 20000 : 600000);
}

// Abends nachheizen: Faellt das Wasser zwischen 18 und 23 Uhr unter 38 Grad, wird Warmwasser freigegeben,
// bis 43 Grad erreicht sind, laengstens 45 Minuten und hoechstens dreimal pro Abend.
constexpr float EVENING_BELOW = 38, EVENING_TARGET = 43;
constexpr int EVENING_RUNS = 3;
#ifdef BOOST_TEST
constexpr int EVENING_FROM = 0, EVENING_TO = 1430, EVENING_MINUTES = 1;
constexpr uint32_t EVENING_PAUSE = 8;
float testTemp = 50;
#else
constexpr int EVENING_FROM = 18 * 60, EVENING_TO = 23 * 60, EVENING_MINUTES = 45;
constexpr uint32_t EVENING_PAUSE = 20 * 60;  // Sekunden nach einem Lauf
#endif
bool eveningOn = true;
struct Evening {
  int32_t day;               // Tag, fuer den runs zaehlt
  int32_t runs;
  uint32_t start, end;       // letzter Lauf
  int16_t startTemp, endTemp;
} evening = {-1, 0, 0, 0, 0, 0};

void eveningTick() {
  static uint32_t next = 0;
  static int cold = 0;
  static bool running = false;
  if ((int32_t)(millis() - next) < 0) return;
  next = millis() + 5000;
  time_t now = time(nullptr);
  if (now < 1700000000L) return;
#ifdef BOOST_TEST
  float f = testTemp;
#else
  const Reading *w = reading(657);
  float f = w ? toFloat(w->r[0], w->r[1]) : NAN;
#endif
  bool valid = f > 5 && f < 90;
  tm t;
  localtime_r(&now, &t);
  int m = t.tm_hour * 60 + t.tm_min, day = t.tm_year * 366 + t.tm_yday;

  if (boost.until && boost.target) {
    running = true;
    if (valid) evening.endTemp = lroundf(f * 100);
    if (boostCancelled) evening.runs = EVENING_RUNS;  // von Hand beendet: heute nicht nochmal
    if (valid && f * 100 >= boost.target && !boostStop) boostStop = boostReached = true;
    return;
  }
  if (running) {  // gerade zu Ende gegangen
    running = false;
    evening.end = now;
    prefs.putBytes("abend2", &evening, sizeof(evening));
  }
  if (evening.day != day) {
    evening.day = day;
    evening.runs = 0;
  }
  bool due = eveningOn && !isOff(1) && !boost.until && valid && f < EVENING_BELOW && m >= EVENING_FROM && m < EVENING_TO &&
             evening.runs < EVENING_RUNS && now - (time_t)evening.end >= (time_t)EVENING_PAUSE;
  cold = due ? cold + 1 : 0;
  if (cold < 3) return;  // erst nach drei Messungen hintereinander
  cold = 0;
  int code;
  eventWhy = BY_EVENING;
  eventClaude = false;
  startBoost(EVENING_MINUTES, lroundf(EVENING_TARGET * 100), code);
  if (code != 200) {
    next = millis() + 300000;
    return;
  }
  evening.runs++;
  evening.start = now;
  evening.startTemp = evening.endTemp = lroundf(f * 100);
  prefs.putBytes("abend2", &evening, sizeof(evening));
}

// Schaltet genau ein Bit (Funktion 5), 1 = aus. Wiederholen ist hier harmlos, der Zielzustand bleibt derselbe.
bool writeFlag(uint16_t reg, bool off) {
  if (reg != OFF_REG[0] && reg != OFF_REG[1]) return false;
  uint16_t before, r;
  if (!readOne(reg, 1, &before)) return false;
  r = before;
  for (int i = 0; i < 3 && (r & 0xFF) != off; i++) {
    uint8_t req[8] = {SLAVE, 5, (uint8_t)(reg >> 8), (uint8_t)reg, (uint8_t)(off ? 0xFF : 0), 0};
    uint16_t c = crc16(req, 6);
    req[6] = c & 0xFF;
    req[7] = c >> 8;
    uint8_t rx[32];
    transferNoEcho(req, sizeof(req), rx, sizeof(rx), 5, 1);
    quietCheck();
    delay(100);
    if (!readOne(reg, 1, &r)) r = before;
  }
  bool ok = (r & 0xFF) == off;
  if ((before & 0xFF) != off) logEvent(reg, before & 0xFF, off, ok);
  for (size_t k = 0; k < TOTAL; k++)
    if (VALUES[k].reg == reg) {
      readings[k].r[0] = r;
      readings[k].at = millis();
    }
  return ok;
}

void savePower() { prefs.putBytes("power", &power, sizeof(power)); }

// Bringt den Regler auf den gewuenschten Stand. false = noch nicht gelungen, powerTick versucht es weiter.
bool applyPower() {
  bool all = true;
  for (int i = 0; i < 2; i++) {
    if (power.applied[i] == isOff(i)) continue;
    eventWhy = powerWhy;
    eventClaude = powerWho;
    if (writeFlag(OFF_REG[i], isOff(i))) power.applied[i] = isOff(i);
    else all = false;
  }
  if (isOff(1) && boost.until) boostStop = true;
  savePower();
  return all;
}

void powerTick() {
  static uint32_t next = 0, retry = 0;
  static uint8_t seen[2] = {};
  if ((int32_t)(millis() - next) < 0) return;
  next = millis() + 5000;
  const Reading *r[2] = {reading(OFF_REG[0]), reading(OFF_REG[1])};
  if (!r[0] || !r[1]) return;
  if (!powerKnown) {  // erster Start mit dieser Funktion
    for (int i = 0; i < 2; i++) power.hand[i] = power.applied[i] = (r[i]->r[0] & 0xFF) == 1;
    powerKnown = true;
    savePower();
  }
  uint32_t now = time(nullptr);
  if (power.until && now > 1700000000UL && now >= power.until) {
    power.lock[0] = power.lock[1] = 0;
    power.until = 0;
    powerWhy = BY_LOCKEND;
    powerWho = 0;
    savePower();
  }
  bool open = false;
  for (int i = 0; i < 2; i++) {
    uint8_t cur = (r[i]->r[0] & 0xFF) == 1;
    if (cur == isOff(i)) {
      seen[i] = 0;
      power.applied[i] = cur;
    } else if (cur != power.applied[i]) {  // am Display umgeschaltet: gilt, wenn es zweimal hintereinander so steht
      if (++seen[i] < 2) continue;
      seen[i] = 0;
      eventWhy = BY_DISPLAY;
      eventClaude = 0;
      logEvent(OFF_REG[i], power.applied[i], cur, true);
      power.hand[i] = power.applied[i] = cur;
      if (!cur) power.lock[i] = 0;
      if (!power.lock[0] && !power.lock[1]) power.until = 0;
      savePower();
    } else open = true;
  }
  if (open && (int32_t)(millis() - retry) >= 0) retry = millis() + (applyPower() ? 0 : 15000);
}

// Fuer Webseite und API. heat/water: 1 = laeuft nach Zeitplan, 0 = aus (tatsaechlicher Stand im Regler)
String powerJson() {
  uint32_t now = time(nullptr);
  const Reading *o = reading(4945);
  auto b = [](bool v) { return String(v ? 1 : 0); };
  return "{\"heat\":" + (powerKnown ? b(!power.applied[0]) : String("null")) + ",\"water\":" + (powerKnown ? b(!power.applied[1]) : String("null")) +
         ",\"pending\":" + b(power.applied[0] != isOff(0) || power.applied[1] != isOff(1)) + ",\"handHeat\":" + b(!power.hand[0]) + ",\"handWater\":" + b(!power.hand[1]) +
         ",\"lockHeat\":" + b(power.lock[0]) + ",\"lockWater\":" + b(power.lock[1]) +
         ",\"lockMinutes\":" + (power.until ? String(power.until > now ? (power.until - now + 59) / 60 : 0) : String("null")) +
         ",\"compressor\":" + (o ? b(o->r[0] & 1) : String("null")) + "}";
}

// Heiztemperatur nach echter Aussentemperatur. Der Fuehler der Anlage steht fest auf 0 Grad, daher ist der
// Ruecklauf-Sollwert immer Register 1089 + Zuschlag (Steigung * Einsatzpunkt). Original: 25 % ab 10 Grad = 2,5 K.
// Seit test-33 steht die Steigung auf 0, damit das Display denselben Wert zeigt wie die Webseite.
// Ruecklauf-Sollwert = Sollwert Temperatur (stellt der Benutzer ein) + Aufschlag (0,25 K je Grad unter 10 Grad, 24-h-Mittel).
// Quelle: Open-Meteo, Standort auf 0,1 Grad gerundet. Ohne Daten seit 24 Stunden gilt wieder der Standard.
constexpr float SOLL_STD = 26, SOLL_MIN = 20, SOLL_MAX = 30, ADD_STD = 2.5f, REAL_MIN = 20, REAL_MAX = 32.5f;
constexpr uint32_t AUTO_PAUSE = 10 * 3600;  // hoechstens zweimal am Tag verstellen
bool autoOn = true;
float soll = SOLL_STD;                      // Sollwert Temperatur
float addNow = NAN;                         // Aufschlag, der gerade gilt
float outNow = NAN, outMean = NAN;
uint32_t outAt = 0;                         // millis der letzten gueltigen Antwort
uint32_t autoLast = 0;                      // Unix-Zeit der letzten Verstellung
bool autoFailsafe = false;

// Liest {"hourly":{...,"temperature_2m":[a,b,...]}}: letzter Wert = jetzt, Mittel ueber alle.
bool parseWeather(const char *json, float &now, float &mean) {
  const char *p = strstr(json, "\"temperature_2m\":[");
  if (!p) return false;
  p = strchr(p, '[') + 1;
  float sum = 0, last = NAN;
  int n = 0;
  while (*p && *p != ']') {
    char *e;
    float f = strtof(p, &e);
    if (e == p) return false;  // null oder abgeschnitten
    if (f < -40 || f > 45) return false;
    sum += last = f;
    n++;
    p = *e == ',' ? e + 1 : e;
  }
  if (*p != ']' || n < 20) return false;
  now = last;
  mean = sum / n;
  return true;
}

void pollWeather() {
  static uint32_t next = 15000;
  if ((int32_t)(millis() - next) < 0 || WiFi.status() != WL_CONNECTED) return;
  next = millis() + 600000;
  WiFiClientSecure c;
  c.setInsecure();  // ohne Zertifikatspruefung; falsche Werte fangen die Grenzen in parseWeather und idealAdd ab
  c.setHandshakeTimeout(5);
  if (!c.connect("api.open-meteo.com", 443, 4000)) return;
  c.print("GET /v1/forecast?latitude=" WEATHER_LAT "&longitude=" WEATHER_LON "&hourly=temperature_2m&past_hours=24&forecast_hours=1&timeformat=unixtime "
          "HTTP/1.0\r\nHost: api.open-meteo.com\r\n\r\n");
  static char buf[3000];
  size_t n = 0;
  uint32_t t = millis();
  while (millis() - t < 4000 && n < sizeof(buf) - 1 && (c.connected() || c.available())) {
    int got = c.available() ? c.read((uint8_t *)buf + n, sizeof(buf) - 1 - n) : 0;
    if (got > 0) n += got;
    else delay(2);
  }
  c.stop();
  buf[n] = 0;
  if (!parseWeather(buf, outNow, outMean)) return;
  outAt = millis();
  next = millis() + 3600000;
}

// Was der Regler zu 1089 dazurechnet, NAN = gerade nicht bekannt.
float curveExtra() {
  const Reading *s = reading(1121), *e = reading(1057);
  return s && e ? toFloat(s->r[0], s->r[1]) * toFloat(e->r[0], e->r[1]) / 100 : NAN;
}

float half(float f) { return roundf(f * 2) / 2; }
float idealAdd() { return autoFailsafe ? ADD_STD : 0.25f * constrain(10 - outMean, 0.0f, 24.0f); }
float realTarget() { return constrain(half(soll + addNow), REAL_MIN, REAL_MAX); }

void saveSoll(float s, float a) {
  if (s != soll) prefs.putFloat("soll", s);
  if (a != addNow) prefs.putFloat("add", a);
  soll = s;
  addNow = a;
}

// Neuer Aufschlag faellig? Kleine Schwankungen (unter 0,35 K) bleiben ohne Wirkung.
bool addDue() { return half(idealAdd()) != addNow && fabsf(idealAdd() - addNow) >= 0.35f; }

// Verstellung am Display der Heizung uebernehmen: der Sollwert Temperatur geht mit, der Aufschlag bleibt.
// true = noch ungeklaert, die Automatik darf nicht eingreifen. Zaehlt erst, wenn der Wert 15 Sekunden lang steht.
bool adoptDisplay(float cur, float extra) {
  if (cur == knownBase) {
    seenBase = NAN;
    return false;
  }
  if (isnan(knownBase) || cur == autoPending) {
    setKnown(cur);
    return false;
  }
  if (cur != seenBase) {
    seenBase = cur;
    return true;
  }
  saveSoll(cur + extra - addNow, addNow);
  eventWhy = BY_DISPLAY;
  eventClaude = false;
#ifndef BOOST_TEST
  logEvent(1089, lroundf(knownBase * 100), lroundf(cur * 100), true);
#endif
  setKnown(cur);
  return false;
}

void autoTick() {
  static uint32_t next = 0;
  if ((int32_t)(millis() - next) < 0) return;
  next = millis() + 15000;
  uint32_t now = time(nullptr);
  autoFailsafe = millis() - outAt > 86400000UL;  // outAt = 0: seit dem Start nichts bekommen
  const Reading *r = reading(1089);
  if (!r) return;
  float current = toFloat(r->r[0], r->r[1]), extra = curveExtra(), target;
  if (!isfinite(current) || !isfinite(extra)) return;
  if (isnan(addNow)) {  // erster Start mit dieser Rechnung
    float real = (isnan(knownBase) ? current : knownBase) + extra, a = constrain(real - soll, 0.0f, 6.0f);
    saveSoll(real - a, a);
  }
  if (adoptDisplay(current, extra)) return;
  if (current + extra < REAL_MIN || current + extra > REAL_MAX) return;  // am Display bewusst ausserhalb der Grenzen eingestellt: so lassen
  if (!autoOn || now < 1700000000UL || (!outAt && !autoFailsafe) || boost.until) return;
  bool step = addDue() && now - autoLast >= AUTO_PAUSE;
  bool missed = fabsf(realTarget() - extra - current) >= 0.3f && now - autoLast >= 3600;  // letztes Schreiben kam nicht an
  if (!step && !missed) return;
  float oldSoll = soll, oldAdd = addNow;
  if (step) saveSoll(half(soll), half(idealAdd()));
  target = realTarget() - extra;
  int code;
  eventWhy = BY_AUTO;
  eventClaude = false;
  writeTemp(1089, target, code);
  if (code != 200 && code != 502) {
    saveSoll(oldSoll, oldAdd);
    return;
  }
  autoLast = now;
  prefs.putUInt("autoLast", autoLast);
}

// [ein, aussen jetzt, Mittel, Sollwert Temperatur, Aufschlag, Notwert aktiv]
String autoJson() {
  auto n = [](float f) { return isfinite(f) ? String(f, 1) : String("null"); };
  return String(autoOn ? "[1," : "[0,") + (outAt ? n(outNow) + "," + n(outMean) : String("null,null")) + "," + (isnan(addNow) ? String("null") : n(soll)) + "," +
         n(addNow) + "," + (autoFailsafe ? 1 : 0) + "]";
}

// Probiert Baudraten und Paritaeten mit derselben Leseabfrage (Register 433).
String probe() {
  struct Cfg { uint32_t cfg; const char *name; };
  const Cfg cfgs[] = {{SERIAL_8N1, "8N1"}, {SERIAL_8E1, "8E1"}, {SERIAL_8N2, "8N2"}};
  const uint32_t bauds[] = {9600, 19200, 38400, 4800, 57600, 115200};
  const uint8_t req[8] = {0x01, 0x03, 0x01, 0xB1, 0x00, 0x02, 0x95, 0xD0};
  uint8_t rx[64];
  String s = "Einstellungen durchprobieren (nur lesend)\n";
  for (uint32_t b : bauds)
    for (const Cfg &c : cfgs) {
      openPort(b, c.cfg);
      size_t n = transfer(req, sizeof(req), rx, sizeof(rx), 400);
      bool echo = findBytes(rx, n, req, sizeof(req)) >= 0 && n < sizeof(req) + 5;
      bool ok = !echo && findFrame(rx, n) >= 0;
      s += String(b) + " " + c.name + ": " + hexText(rx, n) + (ok ? "  <<< GUELTIG" : echo ? "  Echo" : "") + "\n";
    }
  openPort();
  return s;
}

// Prueft Versorgung und Leitungen des RS232-Moduls elektrisch. Nur ohne Heizung benutzen.
const char *level(int pin) {
  pinMode(pin, INPUT_PULLDOWN);
  delay(5);
  int down = digitalRead(pin);
  pinMode(pin, INPUT_PULLUP);
  delay(5);
  int up = digitalRead(pin);
  pinMode(pin, INPUT);
  return down && up ? "HIGH (getrieben)" : !down && !up ? "LOW (getrieben)" : "offen";
}

String follow(int from, int to) {
  String s = "IO" + String(from) + " -> IO" + to + ": ";
  int good = 0;
  pinMode(from, OUTPUT);
  gpio_set_drive_capability((gpio_num_t)from, GPIO_DRIVE_CAP_0);
  for (int i = 0; i < 20; i++) {
    int bit = i & 1;
    pinMode(to, bit ? INPUT_PULLDOWN : INPUT_PULLUP);  // zieht gegen den erwarteten Pegel
    digitalWrite(from, bit);
    delay(5);
    good += digitalRead(to) == bit;
  }
  pinMode(from, INPUT);
  gpio_set_drive_capability((gpio_num_t)from, GPIO_DRIVE_CAP_DEFAULT);
  return s + good + "/20 richtig\n";
}

String diag() {
  Serial2.end();
  String s = "Leitungsdiagnose (nur ohne Heizung)\n";
  for (int on = 1; on >= 0; on--) {
    pinMode(PIN_POWER, OUTPUT);
    digitalWrite(PIN_POWER, on);
    delay(500);
    s += String("Modul ") + (on ? "EIN" : "AUS") + ": IO16 " + level(16) + ", IO17 " + level(17) + "\n";
  }
  digitalWrite(PIN_POWER, HIGH);
  delay(500);
  // Haengt ein Modul an IO21, halten dessen Kondensatoren die Spannung kurz.
  pinMode(PIN_POWER, INPUT_PULLDOWN);
  uint32_t t = micros();
  while (digitalRead(PIN_POWER) && micros() - t < 200000) {}
  s += "IO21 Entladezeit: " + String(micros() - t) + " us (wenige us = nichts angeschlossen)\n";
  pinMode(PIN_POWER, OUTPUT);
  digitalWrite(PIN_POWER, HIGH);
  delay(500);
  s += "Pegel folgt mit Bruecke 2-3:\n" + follow(17, 16) + follow(16, 17);
  openPort();
  return s;
}

// Misst, ob und wie lange RX nach einer fallenden Flanke auf TX mitgeht (Modul an und aus).
String edge() {
  Serial2.end();
  String s = "Flankenmessung, TX=IO" + String(pinTx) + " RX=IO" + pinRx + "\n";
  for (int on = 1; on >= 0; on--) {
    digitalWrite(PIN_POWER, on);
    pinMode(pinTx, OUTPUT);
    digitalWrite(pinTx, on);
    pinMode(pinRx, INPUT_PULLUP);
    delay(500);
    for (int i = 0; i < 4; i++) {
      digitalWrite(pinTx, HIGH);
      delay(20);
      int idle = digitalRead(pinRx), low = 0, total = 0;
      long first = -1;
      uint32_t t = micros();
      digitalWrite(pinTx, LOW);
      while (micros() - t < 5000) {
        total++;
        if (!digitalRead(pinRx)) {
          if (first < 0) first = micros() - t;
          low++;
        }
      }
      s += String("Modul ") + (on ? "EIN" : "AUS") + ": Ruhe " + idle + ", LOW " + 100.0f * low / total +
           " % der 5 ms, zuerst nach " + first + " us\n";
    }
  }
  digitalWrite(PIN_POWER, HIGH);
  delay(200);
  openPort();
  return s;
}

// Mitschrift mit Zeitstempeln: n-mal dieselbe Leseanfrage, danach jeweils listen ms lauschen.
// flush > 0 sendet vorher so viele FF-Bytes und wartet gap ms (verwirft Reste im Empfangspuffer des Reglers).
String trace(uint8_t fc, uint16_t reg, uint16_t count, int n, int listen, int flush, int gap) {
  uint8_t req[8] = {SLAVE, fc, (uint8_t)(reg >> 8), (uint8_t)reg, (uint8_t)(count >> 8), (uint8_t)count};
  uint16_t c = crc16(req, 6);
  req[6] = c & 0xFF;
  req[7] = c >> 8;
  String s;
  for (int k = 0; k < n; k++) {
    s += "#" + String(k + 1);
    if (flush) {
      for (int i = 0; i < flush; i++) Serial2.write(0xFF);
      Serial2.flush();
    }
    uint32_t t = millis();
    char b[16];
    auto record = [&](uint32_t ms) {
      uint32_t begin = millis(), last = 0;
      while (millis() - begin < ms) {
        if (!Serial2.available()) continue;
        uint32_t now = millis();
        if (!last || now - last > 8) {
          snprintf(b, sizeof(b), " [%lu]", (unsigned long)(now - t));
          s += b;
        }
        last = now;
        snprintf(b, sizeof(b), " %02X", Serial2.read());
        s += b;
      }
    };
    if (gap) {
      s += " vorher:";
      record(gap);
    }
    Serial2.write(req, 8);
    Serial2.flush();
    t = millis();
    s += " | Antwort:";
    record(listen);
    s += "\n";
  }
  return s;
}

// Sucht selbst den staerksten Accesspoint und verbindet gezielt mit ihm.
bool connectStrongest(const String &ssid, const String &psk) {
  WiFi.disconnect();
  delay(100);
  int best = -1, n = WiFi.scanNetworks(false, true, false, 300, 0, ssid.c_str());  // gezielt fragen, findet auch versteckte WLANs
  for (int i = 0; i < n; i++)
    if (WiFi.SSID(i) == ssid && (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best))) best = i;
  if (best >= 0) WiFi.begin(ssid.c_str(), psk.c_str(), WiFi.channel(best), WiFi.BSSID(best));
  else WiFi.begin(ssid.c_str(), psk.c_str());
  bool ok = WiFi.waitForConnectResult(15000) == WL_CONNECTED;
  WiFi.scanDelete();
  if (!ok) {  // ohne feste Vorgabe nochmal
    WiFi.disconnect();
    WiFi.begin(ssid.c_str(), psk.c_str());
    ok = WiFi.waitForConnectResult(15000) == WL_CONNECTED;
  }
  WiFi.setSleep(false);
  return ok;
}

// Sucht Accesspoints mit dem eigenen WLAN-Namen und liefert das staerkste Signal.
int scanBest(String &list) {
  int best = -127, n = WiFi.scanNetworks(false, true, false, 300, 0, WiFi.SSID().c_str());
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) != WiFi.SSID()) continue;
    best = max(best, (int)WiFi.RSSI(i));
    list += WiFi.BSSIDstr(i) + "  Kanal " + WiFi.channel(i) + "  " + WiFi.RSSI(i) + " dBm" +
            (WiFi.BSSIDstr(i) == WiFi.BSSIDstr() ? "  <- verbunden" : "") + "\n";
  }
  WiFi.scanDelete();
  return best;
}

// Bevorzugtes WLAN aus secrets.ini, das bisherige bleibt als Rueckfall gespeichert.
constexpr bool WLAN_SET = sizeof(WLAN_SSID) > 1 && sizeof(WLAN_PASSWORD) > 8;

bool connectPreferred() {
  if (!connectStrongest(WLAN_SSID, WLAN_PASSWORD) || WiFi.SSID() != WLAN_SSID) return false;
  if (!prefs.getBool("wlanOk", false)) prefs.putBool("wlanOk", true);
  return true;
}

// Haengt er am Rueckfall-WLAN, alle 10 Minuten nachsehen, ob das bevorzugte wieder da ist.
void backToPreferred() {
  static uint32_t last = 0;
  if (!WLAN_SET || millis() - last < 600000 || WiFi.status() != WL_CONNECTED || WiFi.SSID() == WLAN_SSID) return;
  last = millis();
  if (!prefs.getBool("wlanOk", false)) return;  // hat noch nie geklappt, vermutlich falsches Passwort
  int n = WiFi.scanNetworks(false, true, false, 300, 0, WLAN_SSID);
  bool there = false;
  for (int i = 0; i < n; i++) there |= WiFi.SSID(i) == WLAN_SSID && WiFi.RSSI(i) > -80;
  WiFi.scanDelete();
  if (there && !connectPreferred()) connectStrongest(prefs.getString("oldSsid"), prefs.getString("oldPsk"));
}

// Bei schwachem Empfang alle 5 Minuten nach einem deutlich staerkeren Accesspoint suchen.
void roam() {
  static uint32_t last = 0;
  if (millis() - last < 300000 || WiFi.status() != WL_CONNECTED) return;
  last = millis();
  int now = WiFi.RSSI();
  if (now > -65) return;
  String list, ssid = WiFi.SSID(), psk = WiFi.psk();
  if (scanBest(list) >= now + 10) connectStrongest(ssid, psk);
}

String status() {
  return String("Version ") + VERSION + (safeMode ? " (Notbetrieb: nur WLAN und OTA)" : "") +
         "\nIP " + WiFi.localIP().toString() + ", WLAN " + WiFi.SSID() + " " + WiFi.RSSI() + " dBm, AP " + WiFi.BSSIDstr() + "\nRX=IO" + pinRx +
         " TX=IO" + pinTx + ", 9600 8N1\nLaeuft seit " + millis() / 1000 + " s, freier Speicher " + ESP.getFreeHeap() / 1024 +
         " KB\nVerlauf: " + minuteLog.used() + " von " + minuteLog.slots() + " Minuten und " + hourLog.used() + " von " +
         hourLog.slots() + " Stunden, " + dayLog.used() + " von " + dayLog.slots() + " Tagen belegt, Schreibfehler " + logErrors + "\n";
}

void sendText(const String &s) { server.send(200, "text/plain; charset=utf-8", s); }

// Echter Stromverbrauch der Heizung vom Shelly 3EM. Nur lesen, sein Relais wird nie angefasst.
const IPAddress SHELLY = [] { IPAddress a; a.fromString(SHELLY_IP); return a; }();
float shellyWatt = NAN, shellySum = 0;
uint32_t shellyAt = 0, shellyCount = 0;

// Verbrauch heute und gestern aus dem Zaehler des Shelly (Wh), Zaehlerstand von Mitternacht im NVS.
uint32_t dayId = 0, dayBase = 0, dayPrev = 0, dayWh = 0;  // dayPrev 0 = unbekannt

void countDay(const char *json) {
  float sum = 0;
  int n = 0;
  for (const char *p = json; (p = strstr(p, "\"total\":")); n++) sum += atof(p += 8);
  time_t now = time(nullptr);
  if (n != 3 || sum <= 0 || now < 1700000000) return;
  uint32_t wh = lroundf(sum);
  auto idOf = [](time_t t) {
    struct tm l;
    localtime_r(&t, &l);
    return (uint32_t)((l.tm_year + 1900) * 10000 + (l.tm_mon + 1) * 100 + l.tm_mday);
  };
  uint32_t id = idOf(now);
  int32_t used = wh - dayBase;
  if (id == dayId && used < (int32_t)dayWh) {  // Zaehler zurueckgesetzt: bisherigen Verbrauch von heute behalten
    dayBase = wh - dayWh;                      // darf unter null gehen, gerechnet wird nur mit der Differenz
    prefs.putUInt("dayBase", dayBase);
  } else if (id != dayId) {
    struct tm l;
    localtime_r(&now, &l);
    bool next = dayId && dayId == idOf(now - (l.tm_hour + 2) * 3600) && used >= 0;
    dayPrev = next ? used : 0;
    // laenger als einen Tag aus: nur die Summe mehrerer Tage ist bekannt
    if (dayId && id > dayId && !next && used >= 0)
      logDay(dayId, used, constrain((int)lroundf((dayStart(id) - dayStart(dayId)) / 86400.0f), 1, 255));
    dayId = id;
    dayBase = wh;
    prefs.putUInt("dayId", dayId);
    prefs.putUInt("dayBase", dayBase);
    prefs.putUInt("dayPrev", dayPrev);
  }
  dayWh = wh - dayBase;
  if (dayPrev) logDay(idOf(dayStart(dayId, -1) + 43200), dayPrev, 1);  // schreibt nur, wenn der Tag noch fehlt
}

void pollShelly() {
  static uint32_t next = 0;
  if ((int32_t)(millis() - next) < 0 || WiFi.status() != WL_CONNECTED) return;
  next = millis() + 60000;  // bei Fehler erst nach einer Minute wieder, sonst haengt die Webseite
  WiFiClient c;
  if (!c.connect(SHELLY, 80, 400)) return;
  c.print("GET /status HTTP/1.0\r\nHost: " SHELLY_IP "\r\n\r\n");
  static char buf[3000];
  size_t n = 0;
  uint32_t t = millis();
  while (millis() - t < 800 && n < sizeof(buf) - 1 && (c.connected() || c.available()))
    if (c.available()) n += c.read((uint8_t *)buf + n, sizeof(buf) - 1 - n);
    else delay(1);
  c.stop();
  buf[n] = 0;
  const char *p = strstr(buf, "\"total_power\":");
  if (!p) return;
  shellyWatt = atof(p + 14);
  shellyAt = millis();
  countDay(buf);
  shellySum += shellyWatt;
  shellyCount++;
  next = millis() + 10000;
}

// null oder [Restsekunden, alter Beginn, altes Ende]
String boostJson() {
  if (!boost.until) return "null";
  uint32_t now = time(nullptr);
  return "[" + String(boost.until > now ? boost.until - now : 0) + ",\"" + decode('t', &boost.oldBegin) + "\",\"" + decode('t', &boost.oldEnd) + "\"," + boost.target / 100 + "]";
}

// [ein, von, bis, Grenze, Ziel, Laeufe heute, hoechstens, letzter Start, Temperatur Start, Temperatur Ende]
String eveningJson() {
  return String(eveningOn ? "[1," : "[0,") + EVENING_FROM + "," + EVENING_TO + "," + String(EVENING_BELOW, 0) + "," + String(EVENING_TARGET, 0) + "," +
         evening.runs + "," + EVENING_RUNS + "," + evening.start + "," + evening.startTemp + "," + evening.endTemp + "]";
}

const Reading *reading(uint16_t reg) {
  for (size_t k = 0; k < TOTAL; k++)
    if (VALUES[k].reg == reg) return readings[k].at && millis() - readings[k].at < 120000 ? &readings[k] : nullptr;
  return nullptr;
}

// Grund des letzten Starts, wenn er nicht gewollt war: esp_reset_reason oder BOOT_WLAN. 0 = Update oder Neustart per Knopf.
constexpr int BOOT_WLAN = 100;
int bootReason = 0;

// Jede volle Minute einen Datensatz ablegen, sobald die Uhrzeit bekannt ist.
void logTick() {
  static uint32_t lastMinute = 0;
  uint32_t minute = time(nullptr) / 60;
  if (!logPart || minute < 1700000000UL / 60 || minute == lastMinute || millis() < 60000) return;
  lastMinute = minute;
  if (bootReason) {  // Protokoll: "Register" 2 = Neustart des ESP32
    eventWhy = BY_BOOT;
    eventClaude = 0;
    logEvent(2, 0, bootReason, true, time(nullptr) - millis() / 1000);
    bootReason = 0;
  }
  Rec r = {};
  r.time = minute * 60;
  bool any = false;
  for (size_t i = 0; i < LOG_N; i++) {
    const Reading *x = LOG_REGS[i] ? reading(LOG_REGS[i]) : nullptr;
    float f = x ? toFloat(x->r[0], x->r[1]) : NAN;
    r.v[i] = isfinite(f) && fabsf(f) < 320 ? lroundf(f * 100) : NODATA;
    any |= r.v[i] != NODATA;
  }
  // Strom: Mittelwert der Minute vom Shelly, denn die Heizung schaetzt ihn nur
  if (shellyCount) r.v[6] = lroundf(shellySum / shellyCount / 10);
  shellySum = shellyCount = 0;
  if (outAt && millis() - outAt < 7200000UL) r.v[LOG_N - 1] = lroundf(outNow * 100);
  const Reading *o = reading(4945), *st = reading(4929);
  r.out = o ? o->r[0] : 0;
  r.state = st ? st->r[0] : 0;
  if (any) minuteLog.append(r);
  uint32_t hour = r.time / 3600 * 3600;
  static uint32_t doneHour = 0;
  if (doneHour != hour && hourLog.lastTime < hour - 3600) logHour(hour - 3600);
  doneHour = hour;
}

// /log?hours=24: hoechstens rund 300 Punkte, jeder ist der Mittelwert seines Zeitabschnitts.
// Zeile: Zeit, Werte in Hundertsteln wie LOG_REGS, Kompressorlaufzeit in Prozent.
void sendLog() {
  uint32_t hours = constrain(server.arg("hours").toInt(), 1L, 17520L), now = time(nullptr);
  bool hourly = hours > 480;
  Ring &ring = hourly ? hourLog : minuteLog;
  uint32_t step = max<uint32_t>(hourly ? 3600 : 60, hours * 3600 / 300 / 60 * 60), bucket = 0, n = 0, on = 0;
  int32_t sum[LOG_N] = {}, cnt[LOG_N] = {};
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  String s = "{\"now\":" + String(now) + ",\"step\":" + step + ",\"rows\":[";
  bool first = true;
  auto flush = [&] {
    if (!n) return;
    s += (first ? "[" : ",[") + String(min(bucket * step + step / 2, now));
    first = false;
    for (size_t i = 0; i < LOG_N; i++) s += cnt[i] ? "," + String(sum[i] / cnt[i]) : String(",null");
    s += "," + String(on / n) + "]";
    if (s.length() > 2000) {
      server.sendContent(s);
      s = "";
    }
    memset(sum, 0, sizeof(sum));
    memset(cnt, 0, sizeof(cnt));
    n = on = 0;
  };
  ring.each(now - hours * 3600, [&](const Rec &r) {
    if (r.time / step != bucket) {
      flush();
      bucket = r.time / step;
    }
    n++;
    on += hourly ? r.out : (r.out & 1) * 100;
    for (size_t i = 0; i < LOG_N; i++)
      if (r.v[i] != NODATA) {
        sum[i] += r.v[i];
        cnt[i]++;
      }
  });
  flush();
  server.sendContent(s + "]}");
  server.sendContent("");
}

// /days: je Tag [Beginn, Wh, davon Warmwasser Wh, Laufzeit min, Starts, Aussen * 100, Anzahl Tage], aelteste zuerst.
void sendDays() {
  uint32_t days = server.hasArg("n") ? constrain(server.arg("n").toInt(), 1L, 1536L) : 1536;
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  String s = "[";
  bool first = true;
  dayLog.each(time(nullptr) - (days + 1) * 86400, [&](const Rec &r) {
    s += (first ? "[" : ",[") + String(r.time) + "," + dayWhOf(r);
    first = false;
    for (int i = 2; i < 6; i++) s += r.v[i] == NODATA ? String(",null") : "," + String((int)r.v[i] * (i == 2 ? 10 : 1));
    s += "," + String(r.out) + "]";
    if (s.length() > 2000) {
      server.sendContent(s);
      s = "";
    }
  });
  server.sendContent(s + "]");
  server.sendContent("");
}

// Setzt voraus, dass sendCsv() den Kopf der Antwort schon geschickt hat.
void sendDaysCsv() {
  String s = "Datum;Strom kWh;davon Warmwasser kWh;Kompressor Stunden;Starts;Aussen;Tage\n";
  auto cell = [&](const Rec &r, int i, float scale, int digits) {
    String x = r.v[i] == NODATA ? String("") : String(r.v[i] * scale, digits);
    x.replace('.', ',');
    s += ";" + x;
  };
  dayLog.each(0, [&](const Rec &r) {
    time_t t = r.time;
    char b[24];
    strftime(b, sizeof(b), "%d.%m.%Y", localtime(&t));
    String kwh(dayWhOf(r) / 1000.0f, 2);
    kwh.replace('.', ',');
    s += String(b) + ";" + kwh;
    cell(r, 2, 0.01f, 2);
    cell(r, 3, 1 / 60.0f, 1);
    cell(r, 4, 1, 0);
    cell(r, 5, 0.01f, 1);
    s += ";" + String(r.out) + "\n";
    if (s.length() > 3000) {
      server.sendContent(s);
      s = "";
    }
  });
  if (s.length()) server.sendContent(s);
  server.sendContent("");
}

// Alles als Tabelle fuer Excel (Strichpunkt, Komma als Dezimalzeichen).
void sendCsv() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.sendHeader("Content-Disposition", "attachment; filename=heizung-verlauf.csv");
  server.send(200, "text/csv; charset=utf-8", "");
  if (server.arg("art") == "tage") return sendDaysCsv();
  bool hourly = server.arg("art") == "stunden";
  Ring &ring = hourly ? hourLog : minuteLog;
  String s = String(LOG_HEADER) + (hourly ? "Kompressor %;Starts\n" : "Ausgaenge;Zustand\n");
  ring.each(0, [&](const Rec &r) {
    time_t t = r.time;
    char b[24];
    strftime(b, sizeof(b), "%d.%m.%Y %H:%M", localtime(&t));
    s += b;
    for (int16_t v : r.v) {
      if (v == NODATA) snprintf(b, sizeof(b), ";");
      else snprintf(b, sizeof(b), ";%s%d,%02d", v < 0 ? "-" : "", abs(v) / 100, abs(v) % 100);
      s += b;
    }
    s += ";" + String(r.out) + ";" + r.state + "\n";
    if (s.length() > 3000) {
      server.sendContent(s);
      s = "";
    }
  });
  if (s.length()) server.sendContent(s);
  server.sendContent("");
}

// Eigener Header: fremde Webseiten koennen ihn ohne Erlaubnis nicht mitschicken. Merkt sich den Ausloeser fuers Protokoll.
bool allowed(Why why) {
  if (!server.hasHeader("X-Heizung")) {
    server.send(403, "text/plain", "Nur ueber die Webseite.");
    return false;
  }
  eventWhy = why;
  String who = server.header("X-Heizung");
  eventClaude = who == "claude" ? 1 : who == "1" ? 0 : 2;
  return true;
}

// Neueste 200 Aenderungen: [Zeit, Register, alt, neu, bestaetigt, Grund, Claude]
void sendEvents() {
  String s = "[";
  s.reserve(9000);
  uint32_t from = eventLog.seq > 200 ? eventLog.seq - 200 : 0;
  eventLog.each(0, [&](const Rec &r) {
    if (r.seq < from) return;
    s += (s.length() > 1 ? ",[" : "[") + String(r.time);
    for (int i = 0; i < 6; i++) s += "," + String(i ? (int)r.v[i] : (int)(uint16_t)r.v[i]);
    s += "]";
  });
  server.send(200, "application/json", s + "]");
}

void setupServer() {
  static const char *headers[] = {"X-Heizung"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, [] {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", PAGE);
  });
  server.on("/status", HTTP_GET, [] { sendText(status()); });
  server.on("/restart", HTTP_POST, [] {
    sendText("Startet neu, bitte 20 Sekunden warten.\n");
    prefs.putInt("count", 0);  // gewollter Neustart, kein Fehlstart
    delay(300);
    ESP.restart();
  });
  server.on("/wifi", HTTP_GET, [] {
    String list;
    scanBest(list);
    sendText("Accesspoints in Reichweite\n" + list);
  });
  if (!safeMode) {
    server.on("/loop", HTTP_GET, [] { sendText(loopTest()); });
    server.on("/edge", HTTP_GET, [] { sendText(edge()); });
    // Haelt die Sendeleitung fest auf LOW (fuer das Multimeter), level=1 stellt den Normalzustand her.
    server.on("/hold", HTTP_POST, [] {
      bool low = server.arg("level") == "0";
      if (low) {
        Serial2.end();
        pinMode(pinTx, OUTPUT);
        digitalWrite(pinTx, LOW);
      } else {
        openPort();
      }
      sendText(low ? "Sendeleitung fest LOW\n" : "Normalzustand\n");
    });
    server.on("/diag", HTTP_GET, [] { sendText(diag()); });
    // Ein/Aus: GET = Stand, POST ?heat=0|1 und/oder ?water=0|1
    server.on("/power", HTTP_GET, [] { server.send(200, "application/json", powerJson()); });
    server.on("/power", HTTP_POST, [] {
      if (!allowed(BY_POWER)) return;
      const char *names[2] = {"heat", "water"};
      bool any = false;
      for (const char *n : names) {
        if (!server.hasArg(n)) continue;
        any = true;
        if (server.arg(n) != "0" && server.arg(n) != "1") return server.send(400, "application/json", "{\"error\":\"heat und water: 0 oder 1\"}");
      }
      if (!any) return server.send(400, "application/json", "{\"error\":\"heat oder water fehlt\"}");
      if (!powerKnown) return server.send(503, "application/json", "{\"error\":\"Werte noch nicht gelesen\"}");
      for (int i = 0; i < 2; i++)
        if (server.hasArg(names[i])) power.hand[i] = server.arg(names[i]) == "0";
      powerWhy = BY_POWER;
      powerWho = eventClaude;
      int code = applyPower() ? 200 : 502;
      server.send(code, "application/json", powerJson());
    });
    // Notstrom-Sperre: ?on=1 sperrt beides, mit heat=0 oder water=0 wird dieser Teil ausgelassen, minutes = Ende von selbst. ?on=0 hebt auf.
    server.on("/lock", HTTP_POST, [] {
      if (!allowed(BY_LOCK)) return;
      String on = server.arg("on");
      long minutes = server.arg("minutes").toInt();
      bool parts[2] = {server.arg("heat") != "0", server.arg("water") != "0"};
      if ((on != "0" && on != "1") || (!parts[0] && !parts[1]) || (server.hasArg("minutes") && (minutes < 1 || minutes > 10080)))
        return server.send(400, "application/json", "{\"error\":\"on=0|1, heat=0|1, water=0|1, minutes=1..10080\"}");
      uint32_t now = time(nullptr);
      if (!powerKnown || (minutes && now < 1700000000UL)) return server.send(503, "application/json", "{\"error\":\"Noch nicht bereit\"}");
      for (int i = 0; i < 2; i++) power.lock[i] = on == "1" && parts[i];
      power.until = on == "1" && minutes ? now + minutes * 60 : 0;
      powerWhy = BY_LOCK;
      powerWho = eventClaude;
      int code = applyPower() ? 200 : 502;
      server.send(code, "application/json", powerJson());
    });
    // Sollwert Temperatur, der Aufschlag bleibt
    server.on("/soll", HTTP_POST, [] {
      if (!allowed(BY_HEAT)) return;
      int code = 400;
      float v = server.arg("value").toFloat(), extra = curveExtra();
      if (!isfinite(extra) || isnan(addNow)) return server.send(503, "text/plain; charset=utf-8", "Werte noch nicht gelesen, bitte gleich nochmal.");
      if (!(v >= SOLL_MIN && v <= SOLL_MAX) || v != half(v)) return server.send(400, "text/plain; charset=utf-8", "Erlaubt sind 20 bis 30 °C in Schritten von 0,5.");
      String s = writeTemp(1089, constrain(half(v + addNow), REAL_MIN, REAL_MAX) - extra, code);
      if (code == 200) saveSoll(v, addNow);
      server.send(code, "text/plain; charset=utf-8", s);
    });
    // Umstellung, damit das Display den echten Sollwert zeigt: /scale?slope=0&base=27, Original: /scale?slope=25&base=26
    // Reihenfolge so, dass der Kompressor durch den kurzen Zwischenwert weder startet noch stoppt.
    server.on("/scale", HTTP_POST, [] {
      if (!allowed(BY_SCALE)) return;
      String sl = server.arg("slope"), ba = server.arg("base");
      const Reading *o = reading(4945);
      float base = ba.toFloat();
      if ((sl != "0" && sl != "25") || base < 20 || base > 32.5f || !o) return server.send(400, "text/plain; charset=utf-8", "Ungültig.");
      bool higher = o->r[0] & 1, slopeFirst = (sl == "0") != higher;
      int code = 0;
      String s;
      for (int i = 0; i < 2; i++) {
        if (i) delay(5200);
        bool slope = (i == 0) == slopeFirst;
        s += String(slope ? "Steigung: " : "Einstellwert: ") + writeTemp(slope ? 1121 : 1089, slope ? sl.toFloat() : base, code) + "\n";
        if (code != 200) break;
      }
      server.send(code, "text/plain; charset=utf-8", s);
    });
    // Anhebung 03:00 bis 06:00 (Sollwertaenderung), im Original 3 K
    server.on("/raise", HTTP_POST, [] {
      if (!allowed(BY_HEAT)) return;
      int code = 400;
      String v = server.arg("value");
      String s = v.length() && isDigit(v[0]) ? writeTemp(1377, v.toFloat(), code) : String("Erlaubt sind 0 bis 3 in Schritten von 0,5.");
      server.send(code, "text/plain; charset=utf-8", s);
    });
    server.on("/water", HTTP_POST, [] {
      if (!allowed(BY_WATER)) return;
      int code;
      String s = writeTemp(1809, server.arg("value").toFloat(), code);
      server.send(code, "text/plain; charset=utf-8", s);
    });
    server.on("/auto", HTTP_POST, [] {
      if (!allowed(BY_SWITCH)) return;
      bool on = server.arg("on") == "1";
      if (on != autoOn) logEvent(1, autoOn, on, true);
      autoOn = on;
      autoLast = 0;
      prefs.putBool("auto", autoOn);
      server.send(200, "text/plain; charset=utf-8", autoOn ? "Automatik ist eingeschaltet." : "Automatik ist ausgeschaltet, der Aufschlag bleibt wie er ist.");
    });
    server.on("/evening", HTTP_POST, [] {
      if (!allowed(BY_SWITCH)) return;
      bool on = server.arg("on") == "1";
      if (on != eveningOn) logEvent(0, eveningOn, on, true);
      eveningOn = on;
      prefs.putBool("evening", eveningOn);
      server.send(200, "text/plain; charset=utf-8", eveningOn ? "Abends nachheizen ist eingeschaltet." : "Abends nachheizen ist ausgeschaltet.");
    });
    server.on("/boost", HTTP_POST, [] {
      if (!allowed(BY_BUTTON)) return;
      int code = 200;
      String s = "Wird beendet, die normalen Zeiten kommen zurück.";
      if (server.arg("stop") == "1") {
        boostStop = boostCancelled = boost.until != 0;
        cancelledByClaude = eventClaude;
      }
      else s = startBoost(BOOST_MINUTES, 0, code);
      server.send(code, "text/plain; charset=utf-8", s);
    });
    server.on("/events", HTTP_GET, sendEvents);
#ifdef BOOST_TEST
    // Durchspielen, ohne zu schreiben: soll, add, known, cur (mit Komma: aufeinanderfolgende Minuten), dann later = Aussenmittel
    server.on("/adopttest", HTTP_POST, [] {
      float m = outMean, s0 = soll, a0 = addNow, k = knownBase, ex = server.arg("ex").toFloat();
      bool f = autoFailsafe;
      autoFailsafe = server.arg("fs") == "1";
      saveSoll(server.arg("soll").toFloat(), server.arg("add").toFloat());
      setKnown(server.arg("known").toFloat());
      if (server.hasArg("pend")) autoPending = server.arg("pend").toFloat();
      String s, list = server.arg("cur") + ",";
      for (int i; (i = list.indexOf(',')) > 0; list = list.substring(i + 1)) s += adoptDisplay(list.substring(0, i).toFloat(), ex) ? "wartet " : "ok ";
      s += "| Soll " + String(soll, 1) + " + " + String(addNow, 1) + " = " + String(realTarget(), 1);
      list = server.arg("later") + ",";
      for (int i; (i = list.indexOf(',')) > 0; list = list.substring(i + 1)) {
        outMean = list.substring(0, i).toFloat();
        bool due = addDue();
        if (due) saveSoll(half(soll), half(idealAdd()));
        s += " | " + String(outMean, 1) + " Grad: " + (due ? "neu " : "bleibt ") + String(soll, 1) + " + " + String(addNow, 1) + " = " + String(realTarget(), 1);
      }
      outMean = m, autoFailsafe = f;
      saveSoll(s0, a0);
      setKnown(k);
      sendText(s + "\n");
    });
    // Schaltet wie von Hand am Display, ohne dass die Logik davon weiss
    server.on("/flagtest", HTTP_POST, [] { sendText(writeFlag(OFF_REG[server.arg("i").toInt() & 1], server.arg("off") == "1") ? "ok\n" : "fehler\n"); });
    server.on("/testtemp", HTTP_POST, [] { testTemp = server.arg("v").toFloat(); sendText("ok\n"); });
#endif
    server.on("/log", HTTP_GET, sendLog);
    server.on("/log.csv", HTTP_GET, sendCsv);
    server.on("/days", HTTP_GET, sendDays);
    server.on("/json", HTTP_GET, [] { server.send(200, "application/json", jsonValues(false)); });
    server.on("/meta", HTTP_GET, [] { server.send(200, "application/json; charset=utf-8", metaJson()); });
    server.on("/data", HTTP_GET, [] {
      server.send(200, "application/json", String("{\"ver\":\"") + VERSION + "\",\"polls\":" + polls + ",\"hits\":" + hits + ",\"quiet\":" +
                  (millis() - lastHit) / 1000 + ",\"rssi\":" + WiFi.RSSI() + ",\"day\":[" + (dayId && shellyAt ? String(dayWh) : String("null")) + "," + (dayPrev ? String(dayPrev) : String("null")) + "]" + ",\"watt\":" + (shellyAt && millis() - shellyAt < 90000 ? String(shellyWatt, 0) : String("null")) +
                  ",\"boost\":" + boostJson() + ",\"evening\":" + eveningJson() + ",\"auto\":" + autoJson() + ",\"power\":" + powerJson() + ",\"events\":" + eventLog.seq + ",\"v\":" + jsonValues(true) + "}");
    });
    server.on("/probe", HTTP_GET, [] { sendText(probe()); });
    server.on("/swap", HTTP_POST, [] {
      std::swap(pinRx, pinTx);
      openPort();
      sendText(status());
    });
    server.on("/trace", HTTP_GET, [] {
      auto arg = [](const char *name, long def, long lo, long hi) {
        return server.hasArg(name) ? constrain(server.arg(name).toInt(), lo, hi) : def;
      };
      sendText(trace(arg("fc", 3, 3, 4), arg("reg", 593, 0, 65535), arg("count", 2, 1, 60), arg("n", 5, 1, 12),
                     arg("listen", 500, 20, 3000), arg("flush", 0, 0, 16), arg("gap", 0, 0, 2000)));
    });
    // Freie Leseabfrage: /read?reg=433&count=2&fc=3
    server.on("/read", HTTP_GET, [] {
      uint8_t fc = server.hasArg("fc") ? server.arg("fc").toInt() : 3;
      uint16_t reg = server.arg("reg").toInt();
      long count = server.hasArg("count") ? server.arg("count").toInt() : 2;
      uint16_t regs[125];
      bool alive;
      String s;
      if (count < 1 || count > 125) count = 0;
      if (readRegs(fc, reg, count, regs, s, alive))
        for (int i = 0; i < count; i++) {
          s += String(reg + i) + ": " + regs[i];
          if (i + 1 < count) s += "  float " + String(toFloat(regs[i], regs[i + 1]), 3);
          s += "\n";
        }
      sendText(s);
    });
  }
  server.begin();
}

void setup() {
  pinMode(PIN_POWER, OUTPUT);
  gpio_set_drive_capability((gpio_num_t)PIN_POWER, GPIO_DRIVE_CAP_3);  // volle Stromstaerke
  digitalWrite(PIN_POWER, HIGH);  // versorgt das RS232-Modul
  Serial.begin(115200);

  prefs.begin("boot");
  // Nur Abstuerze zaehlen, nicht das Aus- und Einstecken.
  esp_reset_reason_t why = esp_reset_reason();
  bool crash = why == ESP_RST_PANIC || why == ESP_RST_INT_WDT || why == ESP_RST_TASK_WDT || why == ESP_RST_WDT;
  int boots = crash ? prefs.getInt("count", 0) + 1 : 0;
  prefs.putInt("count", boots);
  bootReason = why == ESP_RST_SW ? 0 : why;
  safeMode = boots >= SAFE_MODE_BOOTS;

  WiFi.setHostname(HOST);
  WiFiManager wm;
  wm.setHostname(HOST);
  wm.setConnectTimeout(30);
  wm.setConfigPortalTimeout(300);
  WiFi.mode(WIFI_STA);
  String ssid = wm.getWiFiSSID(), psk = wm.getWiFiPass();
  bool strongest = false;
  if (WLAN_SET) {
    if (ssid.length() && ssid != WLAN_SSID && (prefs.getString("oldSsid") != ssid || prefs.getString("oldPsk") != psk)) {
      prefs.putString("oldSsid", ssid);
      prefs.putString("oldPsk", psk);
    }
    strongest = connectPreferred();
    if (!strongest && prefs.isKey("oldSsid")) {
      ssid = prefs.getString("oldSsid");
      psk = prefs.getString("oldPsk");
    }
  }
  if (!strongest) strongest = ssid.length() && connectStrongest(ssid, psk);
  if (!wm.autoConnect("Waterkotte-Setup", SETUP_PASSWORD)) {
    prefs.putInt("count", 0);  // kein Absturz, nur kein WLAN
    prefs.putBool("noWlan", true);
    ESP.restart();
  }
  if (!strongest) connectStrongest(WiFi.SSID(), WiFi.psk());
  WiFi.setAutoReconnect(true);
  if (prefs.getBool("noWlan", false)) {
    if (!bootReason) bootReason = BOOT_WLAN;
    prefs.putBool("noWlan", false);
  }

  ArduinoOTA.setHostname(HOST);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.begin();
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "at.pool.ntp.org", "pool.ntp.org");
  if (!safeMode) {
    openPort();
    logBegin();
    if (prefs.getBytesLength("boost") == sizeof(boost)) prefs.getBytes("boost", &boost, sizeof(boost));
    if (prefs.getBytesLength("abend2") == sizeof(evening)) prefs.getBytes("abend2", &evening, sizeof(evening));
    eveningOn = prefs.getBool("evening", true);
    autoOn = prefs.getBool("auto", true);
    soll = prefs.getFloat("soll", SOLL_STD);
    addNow = prefs.getFloat("add", NAN);
    autoLast = prefs.getUInt("autoLast", 0);
    knownBase = prefs.getFloat("known", NAN);
    if (prefs.getBytesLength("power") == sizeof(power)) powerKnown = prefs.getBytes("power", &power, sizeof(power)) == sizeof(power);
#ifdef SEED_BASE  // einmalig: Zaehlerstand von Mitternacht aus Home Assistant
    prefs.putUInt("dayId", SEED_DAY);
    prefs.putUInt("dayBase", SEED_BASE);
    prefs.putUInt("dayPrev", SEED_PREV);
#endif
    dayId = prefs.getUInt("dayId", 0);
    dayBase = prefs.getUInt("dayBase", 0);
    dayPrev = prefs.getUInt("dayPrev", 0);
  }
  setupServer();
  Serial.println("\n" + status());
}

void loop() {
  ArduinoOTA.handle();
  server.handleClient();
  if (!bootCounterCleared && millis() > 60000) {
    prefs.putInt("count", 0);
    bootCounterCleared = true;
  }
  if (!safeMode) {
    poll();
    logTick();
    powerTick();
    boostTick();
    eveningTick();
    pollShelly();
    pollWeather();
    autoTick();
  }
  roam();
  backToPreferred();
  static uint32_t lastWifi = 0;
  if (WiFi.status() == WL_CONNECTED) lastWifi = millis();
  else if (millis() - lastWifi > 120000) {
    prefs.putBool("noWlan", true);
    ESP.restart();
  }
  delay(2);
}
