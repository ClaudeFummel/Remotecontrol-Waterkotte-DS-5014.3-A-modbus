// Verlauf: ein Datensatz (32 Byte) pro Minute, im Ring direkt in der sonst ungenutzten Datenpartition.
// Davon bleiben rund 20 Tage, dazu ein Ring mit Stundenwerten fuer gut 1,5 Jahre
// und einer mit dem Stromverbrauch pro Tag fuer rund 4 Jahre.
// Jeder Block wird nur einmal pro Umlauf geloescht (kein Verschleiss).
#pragma once
#include <Arduino.h>
#include <esp_partition.h>
#include <time.h>

constexpr int16_t NODATA = INT16_MIN;
constexpr size_t LOG_N = 10;
// Letzter Platz: echte Aussentemperatur vom Wetterdienst, der Fuehler der Anlage ist defekt.
const uint16_t LOG_REGS[LOG_N] = {593, 561, 529, 657, 753, 785, 4001, 4033, 817, 0};
const char LOG_HEADER[] = "Zeit;Vorlauf;Ruecklauf;Ruecklauf Soll;Warmwasser;Quelle Ein;Quelle Aus;Elektrisch kW;Waerme kW;Verdampfer;Aussen;";

struct __attribute__((packed)) Rec {
  uint32_t seq, time;
  int16_t v[LOG_N];  // Wert * 100
  uint8_t out, state;
  uint16_t crc;
};
static_assert(sizeof(Rec) == 32, "Datensatz muss 32 Byte haben");
constexpr uint32_t SECTOR = 4096, PER_SECTOR = SECTOR / sizeof(Rec);

const esp_partition_t *logPart = nullptr;
uint32_t logErrors = 0;

uint16_t crc16(const uint8_t *d, size_t n);
bool recValid(const Rec &r) { return r.time > 1700000000UL && r.seq < 100000000UL && crc16((const uint8_t *)&r, 30) == r.crc; }

struct Ring {
  uint32_t firstSector, sectors;
  uint32_t next = 0, seq = 0, lastTime = 0;
  Ring(uint32_t first, uint32_t count) : firstSector(first), sectors(count) {}
  uint32_t slots() const { return sectors * PER_SECTOR; }
  uint32_t used() const { return min(seq, slots()); }
  uint32_t addr(uint32_t slot) const { return firstSector * SECTOR + slot * sizeof(Rec); }

  void begin() {
    int32_t newest = -1;
    uint32_t best = 0;
    Rec r;
    for (uint32_t s = 0; s < slots(); s += PER_SECTOR)
      if (esp_partition_read(logPart, addr(s), &r, sizeof(r)) == ESP_OK && recValid(r) && r.seq >= best) {
        best = r.seq;
        newest = s;
      }
    if (newest < 0) return;
    for (uint32_t i = newest; i < newest + PER_SECTOR; i++) {
      esp_partition_read(logPart, addr(i), &r, sizeof(r));
      if (r.seq != 0xFFFFFFFF || r.time != 0xFFFFFFFF) next = i + 1;  // auch halb geschriebene Plaetze ueberspringen
      if (recValid(r)) {
        seq = r.seq + 1;
        lastTime = r.time;
      }
    }
    next %= slots();
  }

  void append(Rec &r) {
    r.seq = seq;
    r.crc = crc16((const uint8_t *)&r, 30);
    if (next % PER_SECTOR == 0 && esp_partition_erase_range(logPart, addr(next), SECTOR) != ESP_OK) logErrors++;
    if (esp_partition_write(logPart, addr(next), &r, sizeof(r)) != ESP_OK) logErrors++;
    seq++;
    lastTime = r.time;
    next = (next + 1) % slots();
  }

  // Ruft f fuer alle Datensaetze ab "from" auf, aelteste zuerst.
  template <class F> void each(uint32_t from, F f) {
    if (!logPart) return;
    static Rec buf[PER_SECTOR];
    uint32_t start = next / PER_SECTOR + (next % PER_SECTOR ? 1 : 0);
    for (uint32_t i = 0; i < sectors; i++) {
      uint32_t s = (start + i) % sectors;
      if (esp_partition_read(logPart, addr(s * PER_SECTOR), buf, SECTOR) != ESP_OK) continue;
      for (const Rec &r : buf)
        if (recValid(r) && r.time >= from) f(r);
    }
  }
};
Ring minuteLog{0, 224};   // 28672 Minuten = 19,9 Tage
Ring hourLog{224, 108};   // 13824 Stunden = 576 Tage
Ring dayLog{332, 12};     // 1536 Tage
Ring eventLog{344, 8};     // die letzten 1000 Aenderungen an der Heizung

void logBegin() {
  logPart = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (logPart && logPart->size < (224 + 128) * SECTOR) logPart = nullptr;
  if (!logPart) return;
  minuteLog.begin();
  hourLog.begin();
  dayLog.begin();
  eventLog.begin();
}

// Protokoll jeder Aenderung: v[0] Register, v[1] alt, v[2] neu (Temperatur * 100 oder Uhrzeit hh<<8|mm),
// v[3] bestaetigt, v[4] Grund, v[5] 1 = von Claude ausgeloest
enum Why : uint8_t { BY_HEAT = 1, BY_WATER, BY_BUTTON, BY_EVENING, BY_EXPIRY, BY_CANCEL, BY_SWITCH, BY_TEST, BY_REACHED, BY_AUTO, BY_DISPLAY, BY_SCALE, BY_POWER, BY_LOCK, BY_LOCKEND, BY_BOOT };
uint8_t eventWhy = 0;
uint8_t eventClaude = 0;  // 0 Webseite oder von selbst, 1 Claude, 2 anderes Geraet ueber die API

void logEvent(uint16_t reg, int16_t before, int16_t after, bool ok, uint32_t when = 0) {
  if (!logPart) return;
  Rec r = {};
  r.time = max<uint32_t>(when ? when : time(nullptr), 1700000001UL);  // Uhrzeit unbekannt: Platzhalter
  int16_t v[] = {(int16_t)reg, before, after, ok, eventWhy, eventClaude};
  memcpy(r.v, v, sizeof(v));
  eventLog.append(r);
}

// Fasst eine volle Stunde aus den Minutenwerten zusammen. out = Kompressorlaufzeit in Prozent, state = Anzahl Starts.
// Temperaturen der Anlage zaehlen nur bei laufendem Kompressor (sonst misst man stehendes Wasser), Soll,
// Warmwasser und Leistung ueber die ganze Stunde. Lief er nicht, gilt der normale Mittelwert.
void logHour(uint32_t hourStart) {
  int32_t all[LOG_N] = {}, allN[LOG_N] = {}, run[LOG_N] = {}, runN[LOG_N] = {};
  uint32_t n = 0, on = 0, starts = 0;
  int before = -1;
  minuteLog.each(hourStart - 60, [&](const Rec &r) {
    if (r.time >= hourStart + 3600) return;
    bool active = r.out & 1;
    if (r.time >= hourStart) {
      n++;
      on += active;
      starts += active && before == 0;
      for (size_t i = 0; i < LOG_N; i++) {
        if (r.v[i] == NODATA) continue;
        all[i] += r.v[i];
        allN[i]++;
        if (active) {
          run[i] += r.v[i];
          runN[i]++;
        }
      }
    }
    before = active;
  });
  if (!n) return;
  Rec h = {};
  h.time = hourStart;
  for (size_t i = 0; i < LOG_N; i++) {
    uint16_t g = LOG_REGS[i];
    bool plant = g == 593 || g == 561 || g == 753 || g == 785 || g == 817;
    h.v[i] = plant && runN[i] ? run[i] / runN[i] : allN[i] ? all[i] / allN[i] : NODATA;
  }
  h.out = on * 100 / n;
  h.state = starts;
  hourLog.append(h);
}

// Tageswert. v[0..1] Verbrauch in Wh laut Zaehler, v[2] davon Warmwasser in 10 Wh, v[3] Laufzeit in Minuten,
// v[4] Starts, v[5] Aussentemperatur * 100, out = Anzahl Tage (mehr als 1, wenn der ESP32 ueber Mitternacht aus war).
// v[2..5] kommen aus den Minutenwerten und fehlen, wenn davon zu wenige da sind.
uint32_t dayStart(uint32_t id, int plus = 0) {  // id = JJJJMMTT
  struct tm l = {};
  l.tm_year = id / 10000 - 1900;
  l.tm_mon = id / 100 % 100 - 1;
  l.tm_mday = id % 100 + plus;
  l.tm_isdst = -1;
  return mktime(&l);
}

uint32_t dayWhOf(const Rec &r) { return (uint16_t)r.v[0] | (uint32_t)(uint16_t)r.v[1] << 16; }

void logDay(uint32_t id, uint32_t wh, uint8_t days) {
  uint32_t from = dayStart(id), to = dayStart(id, 1);
  if (!logPart || dayLog.lastTime >= from) return;
  uint32_t n = 0, run = 0, starts = 0, all = 0, hot = 0, outN = 0;
  int32_t out = 0;
  int before = -1;
  if (days == 1) minuteLog.each(from - 60, [&](const Rec &r) {
    if (r.time >= to) return;
    bool active = r.out & 1;
    if (r.time >= from) {
      n++;
      run += active;
      starts += active && before == 0;
      if (r.v[6] != NODATA) {
        all += r.v[6];
        if (r.out & 64) hot += r.v[6];
      }
      if (r.v[LOG_N - 1] != NODATA) {
        out += r.v[LOG_N - 1];
        outN++;
      }
    }
    before = active;
  });
  Rec d = {};
  d.time = from;
  for (size_t i = 0; i < LOG_N; i++) d.v[i] = NODATA;
  d.v[0] = wh & 0xFFFF;
  d.v[1] = wh >> 16;
  if (n >= 1200) {
    if (all) d.v[2] = lroundf((float)wh * hot / all / 10);
    d.v[3] = run;
    d.v[4] = starts;
    if (outN) d.v[5] = out / (int32_t)outN;
  }
  d.out = days;
  dayLog.append(d);
}
