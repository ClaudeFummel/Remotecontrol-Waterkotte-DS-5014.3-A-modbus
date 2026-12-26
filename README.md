# Remotecontrol Waterkotte DS 5014.3 A (Modbus)

Ein ESP32 liest und steuert eine Waterkotte-Erdwärmepumpe **DS 5014.3 A** mit Regler **WPCU.C** über die serielle Schnittstelle (RS232, Modbus RTU). Er bringt eine eigene Webseite mit, es braucht weder Cloud noch Home Assistant.

![Webseite](docs/webseite.jpg)

> **Auf eigene Gefahr.** Getestet nur mit einem einzigen Gerät: Firmware **C 01.02.00 (2009)**. Andere Firmware-Versionen verwenden andere Register. Dort nie schreiben, ohne die Adressen vorher zu prüfen.

## Was es kann

- Alle 158 bekannten Werte anzeigen, mit Verlauf (Minuten für 20 Tage, Stunden für rund 1,5 Jahre) und CSV-Export
- Stromverbrauch pro Tag für rund 4 Jahre, mit Anteil Warmwasser, Laufzeit, Starts und Außentemperatur
- **Heizung nach Außentemperatur regeln**, auch mit defektem Außenfühler (Wetter von Open-Meteo)
- **Heizung und Warmwasser aus- und einschalten**, einzeln oder zusammen, per Knopf oder API
- Notstrom-Sperre, zum Beispiel für eine Victron-Anlage
- Warmwasser sofort heizen ("Jetzt heizen", 30 Minuten)
- Abends nachheizen, wenn das Wasser zu kühl wird
- Verstellungen am Display der Heizung erkennen und übernehmen
- Protokoll aller Änderungen mit Zeit und Auslöser
- Stromverbrauch über einen Shelly anzeigen
- Updates über WLAN (OTA), Notbetrieb nach mehreren Fehlstarts

## So wird die Heiztemperatur berechnet

**Sollwert Temperatur + Aufschlag fürs Wetter = Sollwert Rücklauf**

- *Sollwert Temperatur* stellt der Benutzer ein (Standard 26 °C, gilt ab 10 °C draußen).
- *Aufschlag*: 0,25 °C pro Grad unter 10 °C, gerechnet mit dem Schnitt der letzten 24 Stunden, höchstens 6 °C.
- *Sollwert Rücklauf* wird in Register 1089 geschrieben, höchstens alle 10 Stunden und in Schritten von 0,5 °C.

Damit am Display dieselbe Zahl steht, muss die Steigung der Heizkurve (Register 1121) auf 0 stehen. Umstellen: `POST /scale?slope=0&base=27`, zurück zum Original: `POST /scale?slope=25&base=26`.

Ohne Wetterdaten seit 24 Stunden gilt ein Aufschlag von 2,5 °C. Fällt der ESP32 aus, heizt die Anlage mit dem letzten Wert weiter.

**Bekannte Einschränkung:** Bei defektem Außenfühler schaltet die Anlage das Heizen über 10 °C nicht selbst ab.

## Hardware

- ESP32 D1 mini
- RS232-TTL-Modul (3,3 V) mit DB9-Anschluss

| RS232-Modul | ESP32 |
|---|---|
| VCC | IO21 (vom Programm eingeschaltet) |
| Ausgang zum ESP32 | IO17 (Empfang) |
| Eingang vom ESP32 | IO16 (Senden) |
| GND | GND |

Schnittstelle: 9600 Baud, 8N1, Slave-Adresse 1.

> **Vorsicht:** Am Reglerstecker X5 liegen auf Pin 10 **24 V**. Nie mit ESP32 oder RS232-Modul verbinden. Arbeiten im Gerät nur, wenn alle Sicherungen aus sind, auch die des E-Heizstabs.

## Aufspielen

Voraussetzung ist [PlatformIO](https://platformio.org/).

1. `secrets.example.ini` nach `secrets.ini` kopieren und ausfüllen
2. Erstes Mal per USB: `pio run -e usb -t upload`
3. Mit dem WLAN `Waterkotte-Setup` verbinden und das eigene WLAN eintragen. Alternativ `wlan_name` und `wlan_password` in `secrets.ini` setzen, das geht auch für versteckte WLANs. Klappt dieses WLAN nicht, nimmt der ESP32 das bisherige
4. Danach über WLAN: `pio run -e ota -t upload`. Der ESP32 holt das Update vom PC über Port 48266 ab

Steht der ESP32 in einem abgeschotteten Netz, braucht er in der Firewall: den Shelly (TCP 80), das Internet (UDP 123 für die Uhrzeit, TCP 443 für das Wetter) und für Updates den PC (TCP 48266).

Die Webseite ist dann unter `http://waterkotte-esp.local` erreichbar.

## Schnittstelle

Alle POST-Aufrufe brauchen den Header `X-Heizung`. Das schützt nur vor fremden Webseiten und ist **kein Passwort**. Den ESP32 daher nicht ins Internet stellen.

| Aufruf | Zweck |
|---|---|
| `GET /data` | alle aktuellen Werte als JSON |
| `GET /meta` | Namen und Einheiten der Register |
| `GET /log.csv`, `/log.csv?art=stunden` | Verlauf als Tabelle |
| `GET /days?n=30`, `/log.csv?art=tage` | Stromverbrauch pro Tag als JSON oder Tabelle |
| `GET /events` | Protokoll der Änderungen |
| `GET /read?reg=561&count=2` | einzelne Register lesen |
| `GET /power` | Stand von Heizung, Warmwasser, Sperre und Kompressor |
| `POST /power?heat=0&water=0` | Heizung und/oder Warmwasser aus (0) oder ein (1) |
| `POST /lock?on=1` | Notstrom-Sperre setzen, `on=0` hebt sie auf |
| `POST /soll?value=26` | Sollwert Temperatur (20 bis 30) |
| `POST /auto?on=1` | Automatik ein/aus |
| `POST /water?value=50` | Warmwasser Soll (45 bis 55) |
| `POST /boost`, `/boost?stop=1` | "Jetzt heizen" starten/abbrechen |
| `POST /evening?on=1` | Abends nachheizen ein/aus |
| `POST /raise?value=0` | nächtliche Anhebung (0 bis 3 K) |

### Abschalten und Notstrom-Sperre

Es gibt zwei getrennte Schalter. Eine Funktion läuft nur, wenn beide es erlauben:

- **Ein/Aus** (`/power`) ist der Schalter des Benutzers. Er ist derselbe wie die Knöpfe auf der Webseite.
- **Notstrom-Sperre** (`/lock`) ist für andere Geräte gedacht. Wird sie aufgehoben, gilt wieder der Schalter des Benutzers. Eine im Sommer ausgeschaltete Heizung bleibt also aus.

```
# Notstrom: beides sperren, spätestens nach 4 Stunden von selbst wieder frei
curl -X POST -H "X-Heizung: victron" "http://waterkotte-esp.local/lock?on=1&minutes=240"

# Nur die Heizung sperren, Warmwasser darf laufen
curl -X POST -H "X-Heizung: victron" "http://waterkotte-esp.local/lock?on=1&water=0"

# Netz ist wieder da
curl -X POST -H "X-Heizung: victron" "http://waterkotte-esp.local/lock?on=0"
```

| Antwort | Bedeutung |
|---|---|
| 200 | im Regler gesetzt und zurückgelesen |
| 502 | noch nicht bestätigt, der ESP32 versucht es alle 15 Sekunden weiter |
| 503 | ESP32 gerade gestartet, gleich nochmal versuchen |

Als JSON kommt der Stand zurück: `heat` und `water` (1 = läuft nach Zeitplan, 0 = aus), `compressor` (1 = läuft gerade), `lockMinutes` (Restzeit). Beide Schalter überstehen einen Neustart des ESP32. Wer am Display der Heizung wieder einschaltet, hebt die Sperre für diesen Teil auf.

**Ein laufender Kompressor stoppt nicht immer sofort.** Gemessen an der getesteten Anlage:

| Kompressor lief seit | Sperre wirkt |
|---|---|
| 13 Minuten | nach rund 2 Sekunden |
| 8 Minuten | erst rund 10 Minuten nach dem Start |

Der Regler hält also offenbar eine Mindestlaufzeit von rund 10 Minuten ein. So lange kann die Leistung (2,7 bis 4,4 kW) noch anstehen. Ob er wirklich steht, zeigt `compressor` in `GET /power`.

**Grenzen:** Das ist eine Komfortfunktion und kein Lastschutz. ESP32 und WLAN müssen am Notstrom hängen. Wer die Last sofort loswerden muss, braucht eine Lösung mit Relais oder Schütz.

## Eigenheiten des Reglers

- **Echo:** An der getesteten Anlage liest der Regler seine eigene Antwort als neue Anfrage. Der ESP32 hält die Sendeleitung deshalb fest, solange der Regler antwortet (`transferNoEcho` in `src/main.cpp`).
- **Fließkommazahlen** belegen zwei Register, die untere Hälfte zuerst. Uhrzeiten stehen als Stunde (oberes Byte) und Minute (unteres Byte) in einem Register.
- **Abschaltung** (1009 Heizen, 1729 Warmwasser) ist ein einzelnes Bit und wird mit Funktion 5 geschrieben. Beim Lesen zählt nur das untere Byte.
- **Leistung, Wärme und COP** (4001, 4033, 4065) bleiben bei diesem Gerät immer 0.
- **Nie schreiben:** 3297 (Werkseinstellung), 3313 (Neustart), 3329 (Ausgänge von Hand).

## Dateien

| Datei | Inhalt |
|---|---|
| `src/main.cpp` | Modbus, Regelung, Webserver |
| `src/page.h` | Webseite |
| `src/registers.h` | Registerliste |
| `src/history.h` | Verlauf und Protokoll im Flash |

## Quellen

- Registeradressen: [mfechner/heizung](https://github.com/mfechner/heizung)
- Hintergrund zum WPCU.C: losmuchachos.at
- Wetterdaten: [Open-Meteo](https://open-meteo.com/)
