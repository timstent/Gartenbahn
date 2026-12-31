# Gartenbahn-Steuerung (ohne Cloud) – Version 1.2.0

Steuerung für eine Gartenbahn mit ESP32-Boards: Loks fahren, Weichen schalten, alles im
Browser am Handy oder PC. Ohne Cloud, ohne App und ohne Internet.

> **Getestet auf echter Hardware** (Details im CHANGELOG):
> - Zentrale mit 7 Weichen (davon 2 mit echten Antrieben) und mehreren Loks, eine davon
>   mit Motortreiber Pololu TB67H420 auf dem Gleis
> - Fahren, Stop, Nothalt, Failsafe bei Funkabriss, Fahrt auf dem Gleis unter Last
> - Updates per Paket und per Funk, Flasher, Bedienung von mehreren Geräten gleichzeitig
>
> Noch offen sind z. B. die Reichweite im Garten und das Notfall-WLAN der Lok, siehe
> `ROADMAP.md`.

*English summary: Cloud-free control for a garden railway. A WEMOS D1 Mini ESP32 acts as
the central unit with its own Wi-Fi and a web UI. Locomotives and turnout modules are
ESP32 boards controlled over encrypted, signed ESP-NOW. Firmware can be flashed from the
browser and updated over the air. Documentation is in German. License: GPL-3.0.*

```
 Handy / PC ──WLAN "Gartenbahn"──►  ZENTRALE (D1 Mini ESP32) ── Weichen (bis 14)
                                     │      └──(optional) Heimnetz / Router
                                     │ ESP-NOW (Funk)
                     ┌───────────────┼──────────────────┐
                     ▼               ▼                  ▼
                  LOK 1 … 16    WEICHENMODUL 1 … 4  (je bis 14 Weichen)
```

* **Zentrale:** eigenes WLAN (immer an), optional zusätzlich im Heimnetz,
  Weboberfläche, Weichen, Funk zu Loks und Weichenmodulen, Updates im Browser.
* **Slave** (Ordner `Slave/`): **ein** Sketch für alle Loks **und** Weichenmodule. Ob ein
  Board Lok oder Weichenmodul wird, wählst du beim Hinzufügen im Browser.
* Es werden keine Cloud und keine zusätzlichen Bibliotheken benötigt.

## 0. Schnellstart ohne Arduino IDE: der Flasher

Die Datei **`Gartenbahn-Flasher.html`** (Download unter **Releases** auf GitHub) spielt die Firmware ohne Arduino IDE auf
ein Board. Sie funktioniert ohne Internet, ganz ohne Webseite oder Installation.

1. Die Datei per Doppelklick in **Google Chrome** oder **Microsoft Edge** am PC öffnen.
   Firefox, Safari und Handys können nicht mit USB-Geräten sprechen.
2. Auswählen: **Zentrale** oder **Lok / Weichenmodul**.
3. Auswählen: **Neu einrichten** (löscht das Board komplett) oder **Aktualisieren**
   (WLAN, Kopplung, Loks, Weichen und Pins bleiben erhalten).
4. Board per USB anschließen, **Starten** klicken und den Anschluss wählen.
5. Nach etwa einer Minute ist die Firmware geschrieben und geprüft (MD5). Das Board
   startet neu, und der Flasher zeigt die nächsten Schritte an.

Die Firmware steckt mit in der Datei, deshalb gehört zu jeder Version ihr eigener
Flasher. Zentrale und Slaves immer mit derselben Version flashen. Beim Wechsel eines
Boards zwischen Zentrale und Lok **Neu einrichten** wählen.

Den Flasher neu bauen (nach Code-Änderungen): beide Sketches mit `arduino-cli compile
--output-dir` kompilieren und `Flasher/src/build-flasher.ps1 -BuildDir <Ordner>`
ausführen. Er nimmt die Vorlage `src/flasher-template.html`, esptool-js aus `vendor/`
und die vier Teile Bootloader (0x1000), Partitionstabelle (0x8000), `boot_app0`
(0xE000) und Programm (0x10000).

Wer lieber mit der Arduino IDE arbeitet, folgt den Abschnitten 1 bis 4.

## 1. Arduino IDE vorbereiten

1. Im Boardverwalter **„esp32“ von Espressif** in Version **3.0.7** installieren. Neuere
   Versionen (getestet: 3.3.2) machen den Webserver der Zentrale unzuverlässig.
2. Unter *Werkzeuge* einstellen, für Zentrale **und** Slaves:
   * Board: **„WEMOS D1 MINI ESP32“**
   * Partition Scheme: **„Minimal SPIFFS (Large APPS with OTA)“**

   Damit hat jedes Programm 1,9 MB Platz statt 1,25 MB. Die Aufteilung liegt auch als
   `partitions.csv` im Sketch-Ordner. **Sie lässt sich nur per USB aufspielen, nicht
   über WLAN.** Deshalb beim allerersten Flashen per USB erledigen.

## 2. Zentrale flashen und einrichten

1. Ordner `Zentrale/` öffnen und per USB hochladen. Der serielle Monitor läuft mit
   **115200 Baud**.
2. Die Zentrale startet im **Einrichtungsmodus**: Die Status-LED blitzt kurz, und es
   erscheint das offene WLAN **„Gartenbahn-Setup“**.
3. Handy damit verbinden. Die Einrichtungsseite öffnet sich meist von selbst, sonst
   **http://192.168.4.1** aufrufen.
4. **Schritt 1:** Name und Passwort für das Gartenbahn-WLAN festlegen. Das Passwort
   wird zweimal eingegeben, damit sich kein Tippfehler einschleicht. Es gilt auch für
   Updates aus der Arduino IDE und für das Notfall-WLAN der Loks.
5. **Schritt 2 (optional):** Heimnetz aus der Liste wählen und dessen Passwort eingeben.
6. „Speichern und starten“ antippen. Die Zentrale startet neu, und ab dann ist sie
   * im Gartenbahn-WLAN unter **http://192.168.4.1** erreichbar,
   * im Heimnetz unter **http://gartenbahn.local** bzw. der IP-Adresse, die in den
     Einstellungen angezeigt wird.

Später lässt sich alles unter **⚙ Einstellungen** ändern. Mit „Werkseinstellungen“
setzt du die Zentrale komplett zurück.

**Hinweise zum Heimnetz**
* Das Gartenbahn-WLAN bleibt **immer** an. Die Bahn funktioniert auch, wenn das
  Heimnetz im Garten nicht reicht.
* Die Zentrale übernimmt den Funkkanal des Routers. Loks und Module folgen automatisch.
* Ist das Heimnetz weg, versucht die Zentrale es einmal pro Minute erneut, und zwar
  nur auf dem bekannten Kanal, damit der Funk zu den Slaves nicht gestört wird.
* Android fragt evtl. „Kein Internet, trotzdem verbunden bleiben?“. Mit **Ja** antworten.
* Funk-Region ist Deutschland (Kanäle 1–13). Auch Router auf Kanal 12 oder 13 gehen.
* **Seite lädt im Heimnetz nicht, vor allem in Chrome:** Der Browser macht aus `http://`
  automatisch `https://`, und das kann die Zentrale nicht. Abhilfe:
  1. Adresse komplett mit `http://` eintippen, zur Probe im Inkognito-Tab.
  2. Unter Einstellungen → Datenschutz und Sicherheit → Sicherheit „Immer sichere
     Verbindungen verwenden“ ausschalten.
  3. Unter `chrome://net-internals/#hsts` bei „Delete domain security policies“ die IP
     eintragen, **Delete** tippen und Chrome neu starten.
  4. Ein anderer Browser, z. B. Opera, dient als Gegenprobe.
* **gartenbahn.local** kennen manche Android-Handys nicht. Dann die IP nehmen. Am besten
  vergibst du im Router eine feste IP für die Zentrale.

## 3. Pins und Weichen

### Pin-Namen
Die Weboberfläche zeigt Pins so an, wie sie auf dem Board stehen:

| Aufdruck | D0 | D1 | D2 | D3 | D4 | D5 | D6 | D7 | D8 |
|---|---|---|---|---|---|---|---|---|---|
| GPIO | IO26 | IO22 | IO21 | IO17 | IO16 | IO18 | IO19 | IO23 | IO5 |

Zusätzlich sind diese Pins der inneren Pinreihe sicher nutzbar: **IO4, IO13, IO14,
IO25, IO27, IO32, IO33**.

**Nicht** verwendet werden IO0, IO2, IO12 und IO15, weil sie den Bootvorgang
beeinflussen. Ebenfalls ausgenommen sind IO1 und IO3 (USB-Seriell), IO6–11 (Flash)
und IO34–39 (nur Eingänge). Die Weboberfläche bietet nur die sicheren Pins an.

### Weichen an der Zentrale

| Pin | Funktion |
|-----|----------|
| D0 (IO26) | Status-LED, fest (an = Lok verbunden, blinkt langsam = keine Lok, schnell = Nothalt, kurzes Blitzen = Einrichtung) |
| D8 (IO5) | Umschaltrelais links/rechts, gemeinsam für alle Weichen der Zentrale (änderbar) |
| D1–D7 | Weiche 1–7, wie bisher voreingestellt |
| IO4, 13, 14, 25, 27, 32, 33 | frei für 7 weitere Weichen |

Damit passen **bis zu 14 Weichen** an die Zentrale.

### Weichen verwalten
* **„+ Weiche“** (Fahrübersicht): Namen eingeben, Anschlussort wählen (Zentrale oder
  Weichenmodul) und einen freien Pin auswählen. Angeboten werden nur freie, sichere Pins.
* **Info-Knopf ⓘ** an jeder Weiche: zeigt Anschlussort, Spulen-Pin, Umschaltrelais und
  Stellung. Dort lassen sich Name und Pin ändern und die Weiche entfernen.
* Unter jeder Weiche steht klein, wo sie angeschlossen ist, z. B. „Zentrale · D3 (IO17)“.
* Pin-Änderungen sind mit einem **Warnhinweis** versehen: Der neue Pin muss wirklich
  mit dem Relais dieser Weiche verbunden sein.

### Alle Pins belegt → Weichenmodul
Sind alle sicheren Pins der Zentrale belegt, bietet „+ Weiche“ an, ein **Weichenmodul**
hinzuzufügen. Das ist ein weiterer WEMOS D1 Mini ESP32 mit dem Slave-Sketch, der per Funk
mit der Zentrale verbunden ist.

* Bis zu **4 Module** sind möglich, jedes mit **bis zu 14 Weichen**.
* Jedes Modul hat ein eigenes Umschaltrelais (Standard D8/IO5) und eine eigene
  Status-LED (Standard D5/IO18).
* Das Modul kann direkt bei einer Weichengruppe sitzen. Es braucht nur Strom, keine
  langen Kabel zur Zentrale.
* Ist ein Modul offline, wird die Weiche nicht geschaltet. Die Weiche wird dann rot
  markiert mit dem Hinweis „nicht geschaltet!“.
* Module verwaltest du unter **⚙ Einstellungen → Weichen-Hardware**: Info, Umbenennen,
  Umschaltrelais-Pin, Blinken, Entfernen.

## 4. Slaves flashen und hinzufügen (Loks & Weichenmodule)

**Alle Slaves bekommen denselben Sketch** (Ordner `Slave/`). Er muss nicht angepasst
werden und enthält kein WLAN-Passwort.

1. Board per USB flashen und einschalten. Es sucht die Zentrale auf allen Funkkanälen.
2. In der Weboberfläche auf **„+ Lok hinzufügen“** tippen, oder bei „+ Weiche“ bzw. in
   den Einstellungen auf „Weichenmodul hinzufügen“. Das neue Gerät erscheint nach
   wenigen Sekunden.
3. **Rolle wählen** (🚂 Lok oder 🔀 Weichenmodul) und einen Namen eingeben. „Blinken“
   zeigt, welches Board gemeint ist.
   Bei einer Lok ist darunter die **Pinbelegung** (Vorwärts, Rückwärts, PWM, Licht,
   Status-LED) mit der Standardbelegung vorausgewählt. Ist die Lok anders verdrahtet,
   die Pins hier gleich passend wählen. Die Zentrale überträgt sie nach der Kopplung,
   die Lok startet dafür einmal neu. Dann auf **„Hinzufügen“** tippen.
4. Das Gerät bekommt den **Funk-Schlüssel** der Anlage über einen sicheren
   Schlüsselaustausch, speichert Rolle und Nummer und startet kurz neu. Danach
   bekommt es die WLAN-Zugangsdaten der Zentrale **verschlüsselt** übertragen (für
   Updates und das Notfall-WLAN).

### Lok-Pins
Die Standard-Pins sind wie bisher:

| Pin | Funktion |
|---|---|
| D1 (IO22) | vorwärts |
| D2 (IO21) | rückwärts |
| D3 (IO17) | Geschwindigkeit (PWM, 15 kHz, 8 Bit) |
| D4 (IO16) | Licht |
| D5 (IO18) | Status-LED |

Mit dem **Info-Knopf ⓘ** an der Lok siehst du die aktuelle Belegung. Dort kannst du sie
ändern, **mit Warnhinweis**, denn falsche Pins können Bauteile beschädigen oder die Lok
unkontrolliert fahren lassen. Die Lok prüft die Pins (nur sichere, jeder nur einmal),
speichert sie und startet neu. Im Info-Dialog gibt es außerdem: Umbenennen, Blinken,
Firmware aktualisieren und Entfernen.

### Zusatzfunktionen (Fahrstandlicht, Rauch, …)
Im Info-Dialog ⓘ der Lok unter **„+ Funktion“** legst du bis zu **8 eigene Ein/Aus-Funktionen**
pro Lok an:
* **Name:** einen Vorschlag antippen (z. B. Fahrstandlicht, Rauch, Innenbeleuchtung,
  Rücklicht) oder über **„＋ Eigener Name“** frei benennen, z. B. „Glocke“ (bis 19 Zeichen).
* **Pin:** angeboten werden nur freie, sichere Pins der Lok, also keine Grund-Pins und
  keine anderen Funktionen.
* **„Bei Nothalt und Verbindungsverlust ausschalten“:** empfohlen für Rauchgeneratoren
  und alles, was nicht unbeaufsichtigt weiterlaufen soll. Die Lok schaltet diese
  Funktionen auch selbst ab, wenn der Funk ausfällt.

Die Funktionen erscheinen als Knöpfe in der Lok-Karte, rot hinterlegt bedeutet an. Sie
bleiben an, bis du sie wieder ausschaltest.

> ⚠ Ein ESP32-Pin liefert nur wenige Milliampere (3,3 V). Lampen, LED-Streifen und
> Raucherzeuger immer über einen **Transistor/MOSFET oder ein Relais** anschließen, nie
> direkt.

### Status-LED eines Slaves

| LED | Bedeutung |
|-----|-----------|
| an | verbunden und gekoppelt |
| blinkt schnell | Kopplungsmodus (noch nicht hinzugefügt) |
| blinkt langsam | sucht die Zentrale |
| Doppelblitz | Notfall-WLAN aktiv |
| flackert | „Blinken“ wurde angetippt |

**Entfernen:** im Info-Dialog auf „Entfernen“ tippen. Bei einem Weichenmodul werden
dessen Weichen mit entfernt. Das Gerät geht zurück in den Kopplungsmodus. Alternativ im
seriellen Monitor des Slaves `reset` eingeben (`info` zeigt den Status).

**Notfall-WLAN:** Findet ein Slave 2 Minuten lang keine Zentrale, öffnet er das WLAN
**„Lok-XXXXXX“**. Das Passwort ist das deines Gartenbahn-WLANs. Nur ein Board, das noch
nie gekoppelt war, nutzt das Standard-Passwort aus `Slave/config.h` (`gartenbahn`). Unter
http://192.168.4.1 gibt es dann eine Statusseite mit Pins und einen Firmware-Upload.
Verbindet sich 5 Minuten lang niemand damit, sucht der Slave wieder nach der Zentrale.

## 5. Bedienen

* Pro Lok gibt es einen Regler, die Knöpfe **◀ Rück / ■ Stop / Vor ▶**, Licht,
  **⛔ Nothalt** und den Info-Knopf **ⓘ**.
* Die Weichen haben je einen Knopf **Links / Rechts** und den Info-Knopf **ⓘ**.
* Der **NOTHALT** oben (Taste Esc) hält alle Loks sofort an.

Tipp: Im Browser-Menü „Zum Startbildschirm hinzufügen“ wählen, dann verhält sich die
Seite wie eine App.

**Verbindungsanzeige (oben rechts):**
- Grüner Punkt mit **Verbunden** heißt: Alles in Ordnung.
- Gelber Punkt mit **Verbindung schwach** heißt: Von den letzten 12 Anfragen gingen
  mindestens 2 verloren. Mit dem Finger auf der Anzeige siehst du, wie viele angekommen sind.
- Roter Punkt mit **Keine Verbindung** heißt: Die Zentrale antwortet nicht.

Fahr-, Weichen- und Nothalt-Befehle wiederholt die Seite selbst, bis die Zentrale sie
bestätigt. Kommt ein **Stop** oder **Nothalt** auch nach 12 Sekunden nicht an, erscheint
unten ein großer roter Hinweis. Dann den NOTHALT erneut senden und im Zweifel der Lok den
Strom nehmen.

Am zuverlässigsten ist es, das Handy direkt mit dem WLAN der Zentrale zu verbinden
(http://192.168.4.1). Der Weg über den Router im Haus ist im Garten oft schwach.

**Menü ☰ (oben links):** Einstellungen, Hilfe & Anzeigen und Ereignisprotokoll.

**⚙ Einstellungen → Darstellung:** System, Hell oder Dunkel. Die Akzentfarbe ist LGB-Rot,
Nothalt-Knöpfe tragen einen gelben Not-Aus-Ring. Die Wahl gilt pro Handy bzw. PC.

**⚙ Einstellungen → ℹ Hilfe & Anzeigen** erklärt alle Anzeigen direkt in der Oberfläche:
Statusfelder, Farben, was bei Verbindungsverlust passiert, LED-Muster und Fehlersuche.

**⚙ Einstellungen → 📋 Ereignisprotokoll** zeigt die letzten 60 Ereignisse mit Uhrzeit,
z. B. „V100: Verbindung verloren“, „NOTHALT“ oder „Weiche nicht geschaltet“. Wichtige
Ereignisse sind rot markiert. Das hilft, Funklöcher im Garten zu finden. Das Protokoll
wird beim Neustart der Zentrale geleert.

## 6. Sicherheit

### Funk-Schlüssel
* Bei der Ersteinrichtung erzeugt die Zentrale einen **zufälligen 128-Bit-Schlüssel**
  mit dem Hardware-Zufallsgenerator des ESP32.
* **Jedes Funkpaket** wird damit signiert (HMAC-SHA256). Slaves nehmen nur signierte
  Pakete ihrer Zentrale an, und zwar nur neuere als die zuletzt empfangenen. Fremde
  Geräte können deine Bahn also weder steuern noch alte Befehle wiederholen.
* Beim **Koppeln** wird der Schlüssel über einen Schlüsselaustausch (X25519) übertragen,
  niemals im Klartext. Auch WLAN-Zugangsdaten gehen nur verschlüsselt über Funk.
* **Ändern:** ⚙ Einstellungen → Sicherheit → „Funk-Schlüssel ändern …“. Entweder neu
  zufällig erzeugen (empfohlen) oder aus einem eigenen Funk-Passwort mit mindestens
  12 Zeichen ableiten. Das Passwort wird zweimal eingegeben.
  * Eingeschaltete Geräte bekommen den neuen Schlüssel automatisch.
  * Geräte, die gerade **aus** waren, merken beim nächsten Einschalten, dass ihre
    Zentrale einen anderen Schlüssel nutzt. Nach 30 s setzen sie sich selbst zurück und
    erscheinen unter „+ Lok hinzufügen“ als **„Wieder koppeln: …“**, mit altem Namen
    und alter Rolle vorausgefüllt.
* Die **Schlüssel-ID** (6 Zeichen) in den Einstellungen bzw. im seriellen Monitor (`info`)
  dient nur zum Vergleichen. Sie verrät den Schlüssel nicht.

### Gespeicherte Passwörter
* WLAN-Passwörter und der Funk-Schlüssel liegen **verschlüsselt** im Flash (AES-128
  mit Prüfsumme). Der Schlüssel dafür wird aus der eindeutigen Chip-ID abgeleitet. Ein
  kopierter Speicherinhalt ist auf einem anderen Board daher unbrauchbar.
* Über die Weboberfläche und den seriellen Monitor ist **kein** Passwort und kein
  Schlüssel auslesbar. Passwortfelder sind immer leer, nur „neu setzen“ ist möglich.
* **Grenze:** Wer ein Board in der Hand hat und sich auskennt, könnte den Flash
  *desselben* Chips auslesen und entschlüsseln. Vollständig dagegen schützt nur die
  Flash-Verschlüsselung des ESP32. Sie ist **unumkehrbar**: Das Board lässt sich danach
  nur noch eingeschränkt neu flashen. Für eine Gartenbahn würde ich sie nicht
  einschalten.

## 7. Updates

### Der einfache Weg: Update-Paket
Zu jeder Version gehört die Datei **`Gartenbahn-x.y.z.gbu`** (Download unter **Releases** auf GitHub). Sie enthält die
Firmware für die Zentrale und für alle Loks und Weichenmodule.

1. **☰ → Einstellungen → Firmware → Update:** die `.gbu`-Datei auswählen. Die Seite zeigt
   dann, was passieren wird, z. B. „Zentrale 0.3.0-beta → 0.4.0-beta, wird aktualisiert:
   DieselLok, Bahnhof“.
2. **„Alles aktualisieren“** antippen und die Seite offen lassen. Die Zentrale arbeitet
   der Reihe nach:
   1. Slave-Firmware zur Zentrale übertragen
   2. alle eingeschalteten Loks und Weichenmodule nacheinander aktualisieren
   3. sich selbst aktualisieren und neu starten
   4. die Slave-Firmware erneut speichern, damit später eingeschaltete Geräte unten
      einzeln aktualisiert werden können
3. Die Seite lädt danach von selbst neu.

Bricht etwas ab (Handy aus dem WLAN, Lok ausgeschaltet), ist nichts kaputt: Das Paket
lässt sich einfach erneut starten. Was schon aktuell ist, wird übersprungen. Ein
beschädigtes Paket wird an der Prüfsumme erkannt und gar nicht erst übertragen.

Das Paket entsteht zusammen mit dem Flasher über `Flasher/src/build-flasher.ps1`.

### Für Entwickler: einzelne Dateien
Im **Expertenmodus** gibt es zusätzlich die Karte „Einzelne Dateien (.bin)“. Damit lassen
sich Zentrale- und Slave-Firmware wie bisher getrennt hochladen.

### Firmware-Datei erzeugen
In der Arduino IDE **Sketch → Kompilierte Binärdatei exportieren**. Im Sketch-Ordner
entsteht dann `build/…/Zentrale.ino.bin` bzw. `Slave.ino.bin`. Vorher in `version.h`
die Versionsnummer erhöhen.

**Versionsschema:** `a.b.c`, ab der ersten Veröffentlichung `1.0.0`. Fehlerkorrekturen
erhöhen `c`, neue Funktionen `b`. Ändert sich das Funkprotokoll so, dass alte und neue
Geräte sich nicht mehr verstehen, wird `a` erhöht. Verglichen werden nur die Zahlen, deshalb
muss jede neue Version eine höhere Zahl bekommen. Die Testversionen vor 1.0.0 hießen
`0.x.y-beta`.

### Zentrale
**⚙ Einstellungen → Firmware → Zentrale:** `.bin` auswählen und auf „Hochladen“ tippen.
Die Zentrale prüft, ob es wirklich eine Zentrale-Firmware ist, installiert sie und
startet neu.

### Loks und Weichenmodule
1. **⚙ Einstellungen → Firmware → Slaves:** `Slave.ino.bin` hochladen. Die Zentrale
   speichert die Datei.
2. Bei jedem Gerät steht die installierte Version, gegebenenfalls mit „Update
   verfügbar“. An der Lok erscheint außerdem ein **„Update“**-Hinweis.
3. **„Alle aktualisieren“** oder einzeln „Aktualisieren“ antippen. Die Geräte werden
   nacheinander aktualisiert: Jedes verbindet sich kurz mit der Zentrale, lädt die
   Firmware und startet neu.

Alternativ gibt es direkte Wege ohne Zentrale: das Notfall-WLAN mit Upload-Seite oder
die Arduino IDE per WLAN (Port `lok-xxxxxx`, nur im Notfall-WLAN).

**Passwort für Updates aus der Arduino IDE per WLAN:** Es ist das Passwort deines
Gartenbahn-WLANs, an der Zentrale wie an den Slaves. Nur vor der Ersteinrichtung gilt
`gartenbahn`.

**Wichtig**
* Bei jedem Update halten **alle** Loks an.
* Ein Update der Zentrale löscht die gespeicherte Slave-Firmware, weil beide denselben
  Speicherbereich nutzen. Danach die Slave-Firmware einfach erneut hochladen.
* Eine falsche Datei, also Slave-Firmware auf der Zentrale oder umgekehrt, wird
  erkannt und abgelehnt.

### Update direkt von GitHub (ab 1.2.0)
Ist die Zentrale mit dem Heimnetz verbunden, geht es ohne Datei:
**☰ → Einstellungen → Firmware → Update von GitHub → „Nach Update suchen“**. Gibt es eine
neuere Version, zeigt die Zentrale sie an („Was ist neu?“ öffnet die Release-Seite). Mit
**„Jetzt installieren“** lädt sie das Paket selbst, installiert sich, startet neu, lädt
danach die Lok-Firmware und aktualisiert alle eingeschalteten Loks und Weichenmodule. Die
Seite muss dabei nicht offen bleiben. Ausgeschaltete Geräte später unten einzeln
aktualisieren.

So ist das abgesichert:
* **Nur auf Knopfdruck.** Ohne Klick nimmt die Zentrale keinen Kontakt zum Internet auf.
* **Nur GitHub, nur HTTPS.** Verbindungen gehen nur zu `github.com` und den
  Download-Servern von GitHub. Die Zertifikate werden geprüft.
* **Signierte Pakete.** Jedes Paket trägt eine digitale Signatur (ECDSA P-256 über das
  ganze Paket). Der private Schlüssel liegt nur beim Herausgeber, mit Passwort geschützt.
  Die Zentrale kennt nur den öffentlichen Schlüssel (`Zentrale/update_key.h`, die
  Schlüssel-ID steht in der Weboberfläche). Ein verändertes, unsigniertes oder fremd
  signiertes Paket wird verworfen – auch dann, wenn jemand das GitHub-Konto oder die
  Verbindung übernommen hätte. Die neue Firmware wird erst nach geprüfter Signatur
  aktiviert.
* **Nur neuere Versionen.** Ältere Versionen werden nicht angeboten und nicht installiert.
* **Start auf Probe.** Eine neue Zentrale-Firmware läuft zuerst auf Probe. Stürzt sie in
  den ersten 20 s ab oder startet nicht, kehrt die Zentrale beim nächsten Neustart von
  selbst zur vorherigen Version zurück. Beim Paket-Upload von Hand
  endet die Probe schon nach wenigen Sekunden, sobald die Webseite die neue Zentrale wieder
  erreicht und die Lok-Firmware hochlädt.
* Während des Herunterladens sind die Loks angehalten und lassen sich nicht anfahren.

Der Weg über die `.gbu`-Datei bleibt daneben bestehen, z. B. ohne Heimnetz oder für
selbst gebaute Firmware.

### Für Herausgeber: Paket signieren
Einmalig einen Signierschlüssel anlegen (fragt zweimal nach einem Passwort, mindestens
12 Zeichen):

    powershell -ExecutionPolicy Bypass -File Flasher\src\new-signing-key.ps1

Das legt die verschlüsselte Schlüsseldatei unter `%USERPROFILE%\.gartenbahn\` ab und
schreibt den öffentlichen Schlüssel nach `Zentrale/update_key.h`. **Schlüsseldatei und
Passwort sicher aufbewahren** (Kopie z. B. auf einem USB-Stick, Passwort im
Passwort-Manager) und die Schlüsseldatei nie ins Repository legen.

Für jede Version: Firmware bauen, Paket erzeugen (`build-flasher.ps1`) und signieren:

    powershell -ExecutionPolicy Bypass -File Flasher\src\sign-package.ps1 -Package Update\Gartenbahn-x.y.z.gbu

Das signierte Paket unter genau diesem Namen an das GitHub-Release `vx.y.z` hängen.
Eine schon veröffentlichte Datei nicht austauschen, sondern eine neue Versionsnummer
vergeben: GitHub liefert nach einem Tausch noch einige Minuten lang die alte Datei aus.

Wer eine eigene Variante veröffentlicht, trägt in `Zentrale/config.h` bei
`GB_UPDATE_REPO` sein eigenes Repository ein und erzeugt einen eigenen Schlüssel.

## Sicherheitsverhalten

| Situation | Reaktion |
|-----------|----------|
| „■ Stop“ an der Lok | Lok **bremst über die Rampe** bis zum Stillstand |
| Stop/Nothalt geht im WLAN verloren | Seite wiederholt bis zu 12 s, danach großer roter Hinweis |
| Verspäteter alter Fahrbefehl nach Stop | Seite erkennt das 4 s lang und sendet Stop erneut |
| Lok bei der Zentrale „Verbindung verloren“ | Zentrale setzt Tempo und Richtung der Lok auf 0 |
| „⛔ Nothalt“ an der Lok | nur diese Lok hält **sofort** an, ohne Rampe |
| NOTHALT-Knopf oben (oder Taste Esc) | **alle** Loks halten **sofort** an, ohne Rampe |
| Lok hört 2 s nichts von der Zentrale | Lok hält **sofort** an und sucht die Zentrale |
| Funk kommt zurück | Lok bleibt **gesperrt**, bis „Stop“ oder 0 % kommt |
| Lok frisch gekoppelt / neu gestartet | gesperrt, fährt nicht von selbst los |
| Richtungswechsel während der Fahrt | bremst auf 0, schaltet um, beschleunigt wieder |
| Firmware-Update / Pin-Änderung | Motor aus, Lok startet neu |
| Weichenmodul startet | alle Weichen-Ausgänge sofort AUS |
| Weichenimpuls am Modul | auf max. 2 s begrenzt (Schutz der Spulen) |

## Einstellungen in den Dateien

* **Anfahr- und Bremszeit** stellst du pro Lok im Browser ein: ⓘ an der Lok →
  Fahrverhalten, jeweils 0,5–20 s für 0 ↔ 100 %. Standard sind 8 s bzw. 6 s
  (`DEFAULT_ACC_DS`/`DEFAULT_BRK_DS` in `Zentrale/config.h`). „Stop“ nutzt die Bremszeit.
* **PWM-Frequenz** ebenfalls pro Lok unter Fahrverhalten, 30–20000 Hz, Standard 15 kHz
  (`DEFAULT_PWM_HZ`). Niedrige Werte (100–300 Hz) geben alten Motoren mehr Kraft beim
  Anfahren, brummen aber. Hohe Werte (15–20 kHz) sind unhörbar.
* **Anfahrleistung** ebenfalls pro Lok unter Fahrverhalten, 0–60 %, Standard 0. Viele
  Motoren drehen erst ab einer bestimmten Leistung. Mit Anfahrleistung 18 % entspricht
  1 % am Regler 18 % Leistung, 100 % bleiben 100 %. So findest du den Wert: Lok aufbocken,
  Anfahrleistung auf 0, den Regler langsam hochschieben. Der Wert, bei dem die Räder
  drehen, minus 1–2 %, ist die Anfahrleistung.
* **Expertenmodus** (☰ → Einstellungen → Bedienung): Nur dort lassen sich Fahrverhalten,
  PWM und Pins ändern. Die Wahl gilt pro Handy bzw. Browser.
* `Slave/config.h` → `DEFAULT_PIN_…`: Lok-Pins für neue Boards. Später im Browser änderbar.
* `Slave/config.h` → `FALLBACK_AP_PASS`: Passwort des Notfall-WLANs.
* `Zentrale/config.h` → `BOOT_SWITCH_MODE`: Verhalten der Weichen der Zentrale beim
  Einschalten.
* `Zentrale/config.h` → `RELAY_ACTIVE_HIGH`: auf 0 setzen, falls die Relaismodule
  LOW-aktiv sind. Gilt auch für die Weichenmodule.
* `Zentrale/config.h` → `PULSE_MS`, `RELAY_SETTLE_MS`: Impuls- und Relaiszeiten, gelten
  auch für die Module.
* `version.h` (in beiden Ordnern): Versionsnummer. Vor jedem Update erhöhen.
* `protocol.h` und `gbsecure.h` müssen in beiden Ordnern **identisch** sein. Zwei Anlagen
  nebeneinander stören sich nicht, weil jede ihren eigenen Funk-Schlüssel hat.

## Lizenz

Dieses Projekt ist freie Software unter der **GNU General Public License v3.0**
(siehe `LICENSE`). Du darfst es nutzen, verändern und weitergeben. Veränderte Versionen
müssen ebenfalls unter der GPL-3.0 stehen und ihren Quellcode offenlegen.

Der Flasher enthält **esptool-js 0.7.1** von Espressif unter der Apache-2.0-Lizenz
(`Flasher/vendor/esptool-js-LICENSE.txt`). Sie ist mit der GPL-3.0 vereinbar.

## Was gegenüber den alten Sketches korrigiert wurde

* **Weichen beim Start:** Der alte Sketch setzte D1–D7 im `setup()` auf HIGH und
  schaltete sie nie wieder ab. Alle 7 Spulen lagen dadurch Strom, bis die Cloud
  verbunden war. Jetzt sind beim Start alle Ausgänge AUS, danach werden die
  Weichen einzeln nacheinander gepulst.
* **Weiche 2:** Im alten Sketch schaltete „links“ D1 aus statt D2, und „rechts“
  pulste D1 statt D2. Das ist behoben.
* **Kein `delay()` mehr:** Weichen laufen über eine Warteschlange und blockieren
  nichts. Sie werden trotzdem nacheinander geschaltet, weil sich alle das
  Umschaltrelais teilen. Neu ist außerdem: Das Umschaltrelais fällt erst 10 ms
  *nach* der Spule ab.
* **Rampe:** Die alte Rampe funktionierte nur zufällig, nämlich durch die langsame
  serielle Ausgabe mit 9600 Baud. Jetzt ist sie sauber getaktet und einstellbar.
