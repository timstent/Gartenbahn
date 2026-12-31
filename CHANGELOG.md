# Änderungen

## 1.2.0 (2026-12-31)

**Update direkt von GitHub**
- Neuer Bereich „Update von GitHub“ unter ☰ → Einstellungen → Firmware: „Nach Update suchen“
  und „Jetzt installieren“. Die Zentrale lädt das Paket über das Heimnetz, installiert sich,
  lädt danach die Lok-Firmware und aktualisiert alle eingeschalteten Geräte.
- Nur auf Knopfdruck, nur HTTPS zu GitHub (Zertifikate werden geprüft), nur neuere Versionen.
- Pakete müssen digital signiert sein (ECDSA P-256 über das ganze Paket). Erst nach geprüfter
  Signatur wird die neue Firmware aktiviert. Der öffentliche Schlüssel steht in
  `Zentrale/update_key.h`, die Schlüssel-ID in der Weboberfläche.
- Neue Werkzeuge: `Flasher/src/new-signing-key.ps1` (Schlüssel anlegen, mit Passwort
  verschlüsselt) und `Flasher/src/sign-package.ps1` (Paket signieren und prüfen).
- Signierte Pakete lassen sich weiter von Hand hochladen, auch auf Zentralen bis 1.1.0.

**Start auf Probe**
- Eine neue Zentrale-Firmware läuft zuerst auf Probe und wird nach 20 s ohne Absturz
  bestätigt. Startet sie nicht sauber, kehrt die Zentrale beim nächsten Neustart zur
  vorherigen Version zurück. Beim Paket-Upload von Hand endet die Probe früher: sobald die
  Webseite die neue Zentrale wieder erreicht und die Lok-Firmware hochlädt, also nach wenigen Sekunden.

Funkprotokoll unverändert (v7). Lok-Firmware: nur die neue Versionsnummer.

**Hardware-Test (2026-12-31)**
- Umstieg von der veröffentlichten 1.1.0 auf die signierte 1.2.0 mit dem Update-Paket von Hand:
  Zentrale und Lok in rund 40 s aktualisiert, Kopplung, Heimnetz und Pins blieben erhalten.
- Mit einer Test-Zentrale, einer Testlok, einem Test-Repository und einem Testschlüssel:
  Ein nachträglich verändertes und ein unsigniertes Paket wurden abgelehnt, die Zentrale lief
  ohne Neustart weiter.
- Korrekt signiertes Paket: Zentrale und Lok in rund 85 s aktualisiert. Kopplung, Heimnetz und
  Pins blieben erhalten.
- Absichtlich abstürzende, gültig signierte Firmware: Die Zentrale kehrte nach dem ersten
  Absturz von selbst zur vorherigen Version zurück, die Lok blieb auf ihrer Version.

## 1.1.0 (2026-12-31)

**Pinbelegung gleich beim Hinzufügen einer Lok**
- Im Dialog „Gerät hinzufügen“ stehen bei der Rolle „Lok“ jetzt die fünf Grund-Pins
  (Vorwärts, Rückwärts, PWM, Licht, Status-LED) zur Auswahl, vorausgewählt mit der
  Standardbelegung 22/21/17/16/18. Ein Knopf „Standardbelegung“ setzt sie zurück.
- Eine früher gekoppelte Lok („Wieder koppeln“) startet mit ihrer zuletzt bekannten Belegung.
- Die Zentrale prüft die Pins (nur sichere Pins, keiner doppelt, keiner von einer
  Zusatzfunktion belegt) und überträgt sie nach der Kopplung an die Lok, bis zu 5 Versuche.
  Die Lok startet dafür einmal neu. Das Protokoll meldet „Pinbelegung übernommen“.

**Zusatzfunktionen frei benennen**
- Namensvorschläge (Fahrstandlicht, Rauch, Innenbeleuchtung, …) sind jetzt Knöpfe zum Antippen.
- „＋ Eigener Name“ öffnet ein Textfeld für einen freien Namen (bis 19 Zeichen).

Funkprotokoll unverändert (v7): Loks mit älterer Firmware lassen sich weiter steuern. Die
Lok-Firmware hat nur die neue Versionsnummer.

**Hardware-Test (2026-12-31)**
- Mit einer Test-Zentrale und einer Testlok: Pin-Auswahl beim Koppeln und eigene Funktionsnamen.
- Update von 1.0.0 auf 1.1.0 über die Weboberfläche: Zentrale und Lok in einem Durchlauf
  aktualisiert. Kopplung, Pins und Zusatzfunktionen blieben erhalten.

## 1.0.0 (2026-12-04)

Erste öffentliche Version. Inhaltlich gleich mit 0.5.2-beta, nur die Versionsnummer ist neu.
Alle Geräte verstehen sich weiterhin mit den Testversionen ab 0.2.0-beta (Funkprotokoll v7).

Auf echter Hardware getestet sind die Punkte der Testversionen unten. Noch offen sind z. B.
die Reichweite im Garten, das Notfall-WLAN der Lok und der Wechsel des Funk-Schlüssels, siehe
`ROADMAP.md`.

## 0.5.2-beta (2026-12-04)

**Webserver der Zentrale: mehrere Geräte gleichzeitig**

Bisher gingen bis zu 20 % der Anfragen verloren, sobald mehrere Handys oder PCs die Seite offen
hatten. Am WLAN lag das nicht: Der Ping zeigte 0 % Verlust. Die Ursache waren zwei Fehler im
Webserver des ESP32-Kerns 3.0.7, gemessen an der echten Zentrale:

- **Gültige Verbindungen verworfen:**
  - Kamen zwei Anfragen gleichzeitig, wurde die zweite fast immer nicht bedient und
    zurückgesetzt, sobald die erste fertig war (11 von 20).
  - Grund: Der Kern prüft eine neue Verbindung anhand eines Fehlerwerts (`errno`), den die
    vorige Verbindung hinterlassen hat.
  - Die Zentrale löscht diesen Wert jetzt vor jeder Runde.
- **Stumme Verbindungen blockieren:**
  - Browser öffnen Verbindungen auf Vorrat, ohne etwas zu senden. Eine solche Verbindung
    blockierte die Zentrale bis zu 5 s.
  - Wartet eine andere Anfrage, schließt die Zentrale die stumme Verbindung jetzt nach 0,5 s.
- Ein neuerer ESP32-Kern (3.3.2) wurde getestet und war schlechter: keine Antworten mehr, die
  Zentrale hing. Die Firmware wird weiter mit Kern **3.0.7** gebaut.
- Lok-Firmware: nur die Versionsnummer geändert.

**Hardware-Test (2026-12-04)**
- Lasttest an der echten Zentrale: 0 Ausfälle bei 2, 3 und 5 gleichzeitigen Anfragen (vorher bis
  60 %). Eine stumme Verbindung kostet nur noch 0,3 s statt 5 s.
- Update-Paket in einem Durchlauf auf Zentrale, Harzer und Mallet eingespielt.
- Abschlusstest: Handy und Laptop gleichzeitig bedient, Fahren und Weichen erfolgreich.

## 0.5.1-beta (2026-12-04)

Korrekturen aus dem Gleistest mit 0.5.0-beta.

- **Regler sprang beim Losfahren kurz auf 0 %:** Erst Tempo einstellen, dann „Vor“ drücken.
  Ging der Tempo-Befehl im WLAN verloren, kam „Vor“ vor dem Tempo an. Die Seite zeigte so
  lange 0 %, bis die Wiederholung durch war.
  - „Vor“ und „Rück“ schicken das eingestellte Tempo jetzt gleich mit. Ein Befehl statt zwei.
  - Der Regler hält den eingestellten Wert, bis die Zentrale ihn bestätigt (höchstens 7 s).
  - Stop und Nothalt verwerfen den gehaltenen Wert sofort.
- **Ereignisprotokoll:** Einträge dürfen jetzt 99 statt 71 Zeichen lang sein. Vorher fehlte
  z. B. das „%“ hinter der Anfahrleistung.
- In der Simulation getestet: Tempo verloren und dann „Vor“ (Regler bleibt auf 30 %),
  Tempo verloren und dann Stop (kein altes Tempo mehr gesendet, Regler auf 0),
  normale Fahrt mit Umstellen des Reglers.
- Lok-Firmware: nur die Versionsnummer geändert.
- Hardware-Test (2026-12-04): Das Update-Paket ging in einem Durchlauf auf Zentrale und Harzer.
  Die Einstellungen blieben erhalten. Regler auf 30 %, dann „Vor“: Der Regler bleibt auf 30 %.
- Abwärtskompatibilität: Die neue Lok „Mallet“ mit Firmware 0.4.0-beta hat sich mit der Zentrale
  0.5.1-beta gekoppelt und verbunden. Danach kam sie per Funk auf 0.5.1-beta.

## 0.5.0-beta (2026-12-03)

Anlass ist ein Fehler im Gartentest: Der Stopp-Befehl einer fahrenden Lok ging im wackeligen
WLAN verloren. Die Seite hat das nicht bemerkt, und die Lok fuhr weiter.

**Neu: Befehle kommen sicher an**
- Jede Anfrage an die Zentrale hat eine Zeitgrenze. Vorher konnte eine hängende Anfrage
  die Seite lange blockieren.
- Fahrbefehle (Tempo, Richtung, Licht, Funktionen), Weichen und Nothalt werden wiederholt,
  bis die Zentrale sie bestätigt. Stop und Nothalt bis zu 12 s, alles andere bis zu 6 s.
  Das ist gefahrlos, weil diese Befehle einen Zustand setzen („Tempo 30“, „Stop“) und nichts
  hochzählen. Anlegen, Löschen und Umbenennen wird nicht wiederholt.
- Kommt Stop oder Nothalt nicht an, erscheint ein großer roter Hinweis mit dem Knopf
  „NOTHALT erneut senden“.
- Ein neuerer Befehl für dieselbe Lok verwirft die Wiederholungen älterer Befehle. Ein
  verlorenes „Vor“ kann also nicht nach einem Stopp noch ankommen.
- Nach Stop oder Nothalt passt die Seite 4 s lang auf: Steht die Lok bei der Zentrale
  plötzlich wieder auf Fahrt, etwa weil ein alter Befehl verspätet ankam, wird Stop sofort
  erneut gesendet.
- Die Verbindungsanzeige zeigt grün, gelb („Verbindung schwach“) oder rot, ermittelt aus den
  letzten 12 Anfragen.
- Abfragen des Zustands laufen nicht mehr doppelt gleichzeitig. Das entlastet die Zentrale.

**Neu: Anfahrleistung pro Lok** (ⓘ → Fahrverhalten, Expertenmodus)
- 0–60 %. Der Regler beginnt dann bei dieser Leistung: 1 % am Regler = Anfahrleistung,
  100 % = volle Leistung. Gedacht gegen den toten Bereich am Reglerbeginn, beim Harzer etwa
  20 %.
- Umgerechnet wird nur in der Zentrale. Die Lok-Firmware bleibt gleich, Funkprotokoll
  unverändert (v7).

In der Simulation getestet, mit simuliertem Paketverlust von 60 % und 100 % sowie einem
verspätet ankommenden Befehl:
- Stop kam nach einer Wiederholung an.
- Bei Totalausfall gab es nach 12 s die Warnung, nach Rückkehr der Verbindung verschwindet sie.
- Ein verlorenes „Vor“ wurde nach dem Stopp nicht mehr gesendet. Dieser Fehler wurde im Test
  gefunden und behoben.
- Ein verspätetes „Vor“ wurde erkannt und der Stopp nach 0,35 s erneut gesendet.

### Hardware-Test (2026-12-04, Zentrale und Lok „Harzer“)

- Update-Paket über die Zentrale eingespielt; der Harzer hat 0.5.0-beta per Funk bekommen.
- Anfahrleistung 20 %: Der Harzer fährt schon bei 1 % am Regler los.
- Stop (mit Rampe), Nothalt pro Lok und Nothalt für alle: Die Lok hat jedes Mal gehalten,
  obwohl etwa 7 % der Abfragen im WLAN verloren gingen.
- Zentrale während der Fahrt ca. 65 s stromlos: Die Lok sperrt sich und bleibt stehen. Die rote
  Warnung erschien, nach „NOTHALT erneut senden“ mit wieder bestehender Verbindung verschwand sie.
- Weiche 1 und 2 mit echten Weichenantrieben: Links und Rechts schalten einwandfrei.
- Bekannt: Im Ereignisprotokoll werden lange Einträge nach 71 Zeichen abgeschnitten.

## 0.4.0-beta (2026-11-26)

**Neu: Update-Paket – alles mit einem Knopf**
- Eine Datei pro Version: `Update/Gartenbahn-x.y.z.gbu` enthält die Firmware für die
  Zentrale und für die Slaves. Erzeugt wird sie von `Flasher/src/build-flasher.ps1`
  zusammen mit dem Flasher.
- Einstellungen → Firmware → **Update**: Paket wählen, **„Alles aktualisieren“**. Vorher
  zeigt die Seite, was passiert: welche Geräte aktualisiert werden, welche ausgeschaltet
  sind und ob die Zentrale schon aktuell ist.
- Reihenfolge: Slave-Firmware übertragen → Loks und Weichenmodule nacheinander
  aktualisieren → Zentrale aktualisieren und neu starten → Slave-Firmware erneut speichern
  (vorher ging sie beim Zentrale-Update verloren). Jeder Schritt zeigt seinen Fortschritt.
- Prüfsumme (CRC32) für jeden Teil. Ein beschädigtes oder falsches Paket wird abgelehnt,
  bevor etwas übertragen wird. Was schon aktuell ist, wird übersprungen. Ein abgebrochenes
  Update lässt sich einfach erneut starten.
- Während des Updates lädt sich die Seite nicht mehr von selbst neu, erst am Ende.
- Die bisherigen Einzel-Uploads (.bin) gibt es weiterhin im Expertenmodus.

Protokoll unverändert (v7).

**Auf Hardware getestet:** Paket 0.4.0-beta über die Schnittstellen der Zentrale eingespielt,
gleiche Reihenfolge wie „Alles aktualisieren“: Zentrale 0.3.9-test → 0.4.0-beta, TestLok
0.2.0-beta → 0.4.0-beta, DieselLok 0.3.0-beta → 0.4.0-beta. Jede Lok brauchte etwa 10 Sekunden,
die Zentrale etwa 12 Sekunden. Die Kopplung blieb erhalten, beide Loks waren danach online.
Die Slave-Firmware war nach dem Neustart wieder gespeichert. Der Knopf selbst und die
Paket-Prüfung im Browser sind gegen eine Simulation getestet, die Dateiprüfung auch auf der
echten Zentrale.

**Flasher für die Zentrale auf Hardware getestet:** Das Board der DieselLok wurde mit
„Zentrale → Neu einrichten“ geflasht. Es startete als Zentrale 0.4.0-beta im
Einrichtungsmodus („Gartenbahn-Setup“), der Assistent lief durch. Danach hatte das Board
einen neuen, zufälligen Funk-Schlüssel, war mit dem Heimnetz verbunden und hatte
keine gekoppelten Geräte. Die echte Zentrale blieb unberührt.
Tipp aus dem Test: Beim Flashen alle anderen Boards abziehen. Im Port-Fenster von Chrome
sehen zwei CP210x-Einträge gleich aus.

**Weichensteuerung an der Zentrale getestet (Relais, ohne Weichenantriebe):** Neue Zentrale
(eigener Funk-Schlüssel, mit dem Heimnetz verbunden) in der Weichensteuerung. Alle 7 Weichen (D1–D7)
wurden auf Rechts geschaltet, mit Umschaltrelais D8, und zurück auf Links. Die Relais haben
geklickt, jeder Befehl wurde bestätigt. Nach einem Neustart standen alle Weichen auf Links.
Ein langsamer Durchlauf auf Links ergab 7 einzelne Klicks. Die Zentrale lief dabei stabil.
Das WLAN zum Router war am Aufstellort schwach: Viele Befehle kamen erst beim 2. oder
3. Versuch an.

**Erste Lok mit echtem Motor getestet (Harzer, aufgebockt):** Neues Board per Flasher als
Lok eingerichtet und als Lok Nr. 2 gekoppelt. Motortreiber ist ein Pololu TB67H420FTG,
angesteuert über INA1/INA2/PWMA an IO22/IO21/IO17, mit PWM 15 kHz und Standard-Pins.
Getestet:
- Licht an und aus.
- Vorwärts und rückwärts mit 20 %, Anfahrrampe etwa 1,6 s.
- Stopp über die Bremsrampe.
- 60 % und danach NOTHALT für alle: sofort aus, ohne Rampe.
- Failsafe: Zentrale stromlos, die Lok hielt sofort an. Nach dem Neustart der Zentrale
  verband sie sich wieder und blieb stehen.
- Funkabriss bei laufender Zentrale: Die Lok fuhr mit 30 % und wurde kurz stromlos gemacht.
  Die Zentrale erkannte nach etwa 2,5 s „Verbindung verloren“ und setzte das Tempo der Lok
  selbst auf 0. Nach etwa 3 s war die Lok wieder verbunden und blieb stehen.

Außerdem ist die TestLok von der alten auf die neue Zentrale umgezogen: Kopplung per USB-Befehl
`reset` gelöscht, die Lok fand die neue Zentrale auf Kanal 11 von selbst und wurde neu gekoppelt.

## 0.3.0-beta (2026-11-26)

**Neu: Gartenbahn-Flasher**
- `Flasher/Gartenbahn-Flasher.html` spielt die Firmware ohne Arduino IDE auf ein Board,
  direkt aus Chrome oder Edge per USB (Web Serial). Es braucht kein Internet, keine
  Webseite und keine Installation.
- Auswahl: **Zentrale** oder **Lok / Weichenmodul**, dazu **Neu einrichten** (Board
  komplett löschen) oder **Aktualisieren** (Einstellungen bleiben).
- Der Flasher prüft den Chip (nur klassischer ESP32) und zeigt die MAC-Adresse an. Er
  kontrolliert jeden geschriebenen Teil per MD5 und startet das Board danach neu.
  Anschließend zeigt er die nächsten Schritte an.
- Verständliche Fehlermeldungen: kein Anschluss gewählt, Anschluss belegt, keine
  Verbindung (BOOT-Taste). Dazu ein Protokoll zum Kopieren.
- Enthält esptool-js 0.7.1 von Espressif (Apache-2.0). Das Bauskript
  `Flasher/src/build-flasher.ps1` erzeugt die Datei aus den kompilierten Sketches.

- Auf Hardware geprüft (2026-11-26): Lok 2 per „Aktualisieren“ aus Chrome geflasht. Die
  Lok ist danach mit 0.3.0-beta wieder online, Kopplung, Funk-Schlüssel und Pins sind
  erhalten. Danach dieselbe Lok in der Zentrale entfernt, per „Neu einrichten“ gelöscht
  und neu geflasht und wieder gekoppelt: online mit Standardwerten (8 s / 6 s / 15 kHz).
  Das Flashen einer Zentrale ist noch nicht getestet.

Firmware und Protokoll sind gegenüber 0.2.0-beta unverändert (weiterhin v7), nur die
Versionsnummer ist neu.

## 0.2.0-beta (2026-11-22)

**Neu: Zusatzfunktionen pro Lok**
- Bis zu 8 frei benennbare Ein/Aus-Funktionen pro Lok, z. B. Fahrstandlicht, Rauch,
  Innenbeleuchtung.
- Einrichtung über ⓘ an der Lok: Name, Pin (nur freie, sichere Pins) und Warnhinweis
  zur Verdrahtung über einen Treiber.
- Option **„Bei Nothalt und Verbindungsverlust ausschalten“**, empfohlen für Rauch. Sie
  wirkt in der Zentrale und zusätzlich direkt in der Lok, auch ohne Funk.
- Die Funktionsknöpfe erscheinen in der Lok-Karte, rot hinterlegt = an.

**Bedienung**
- Neues Menü **☰** oben links mit Einstellungen, Hilfe & Anzeigen und Ereignisprotokoll.
- Weichen-Schalter: kleinere Schrift und Pfeile, „Rechts“ passt jetzt vollständig.
- Jede Weichengruppe (Zentrale und jedes Weichenmodul) hat einen eigenen **„+“-Knopf**,
  der genau diese Einheit vorauswählt. Eine neue Weiche wird danach in ihrer Gruppe
  kurz hervorgehoben.
- „Zurück“ führt zur vorherigen Seite.

**Behoben (erster Hardware-Test)**
- Weiße Seite beim Aufruf der Zentrale: Die Weboberfläche wird jetzt direkt aus dem
  Flash gesendet statt vorher komplett in den RAM kopiert.
- Einrichtung: Rückmeldung steht jetzt über dem Speichern-Knopf und wird ins Bild
  gescrollt, Live-Hinweis „Passwörter stimmen überein“, Enter/„Fertig“ auf der
  Handy-Tastatur speichert, Zeitlimit mit Fehlermeldung statt endlosem Warten.
- Die Bedienoberfläche öffnet sich auch nach der Einrichtung automatisch, sobald man
  sich mit dem Gartenbahn-WLAN verbindet (Anmeldeseite wie im Einrichtungsmodus).
- Funk-Region auf Deutschland (Kanäle 1–13) gestellt, in Zentrale und Slaves. Vorher
  galten nur die Kanäle 1–11. Funkte der Router auf Kanal 12 oder 13, startete das
  Gartenbahn-WLAN nicht, und Loks hätten die Zentrale dort nicht gefunden.
- Slave: Die MAC-Adresse wurde als 00:00:00:00:00:00 gelesen. Damit war Koppeln
  unmöglich, und das Notfall-WLAN hieß immer „Lok-000000“.
- Slave: Auf kurze Distanz hörte eine Lok die Zentrale auch auf einem Nachbarkanal und
  blieb dort. Die Zentrale sendet ihren Kanal jetzt im Fahrbefehl mit (bisher
  ungenutztes Byte, Protokoll bleibt v6), und die Lok wechselt sofort dorthin.
- Hilfe und README: Abschnitt „Seite lädt im Heimnetz nicht (Chrome erzwingt https)“.

**Neu: Fahrverhalten pro Lok (nach erstem Fahrtest)**
- Die Rampe war mit etwa 1,3 s für 0 → 100 % viel zu hart.
- Jetzt gibt es unter ⓘ → **Fahrverhalten** eine eigene **Anfahrzeit** und **Bremszeit**,
  jeweils 0,5–20 s. Standard: Anfahren 8 s, Bremsen 6 s.
- „Stop“ bremst mit der Bremszeit. Nothalt und Verbindungsverlust halten weiterhin sofort.
- Die Rampe rechnet zeitbasiert und gleichmäßig. Die Zentrale schickt die Werte mit jedem
  Fahrbefehl, die Lok muss dafür nichts speichern.
- **PWM-Frequenz pro Lok**, 30–20000 Hz, Standard 15 kHz. Schnellwahl 100 Hz / 300 Hz /
  1 kHz / 15 kHz / 20 kHz. Sie wirkt sofort ohne Neustart. Auf Hardware geprüft: 30, 100,
  1000, 15000 und 20000 Hz werden genau eingestellt.
- **Bedienung: Standard / Experte** (☰ → Einstellungen, gilt pro Gerät).
  - Nur im Expertenmodus änderbar: PWM-Frequenz, Anfahr- und Bremszeit, Lok-Pins,
    Weichen-Pins und Umschaltrelais.
  - Im Standardmodus werden die Werte nur angezeigt.
- Behoben: Der Empfangspuffer der Loks war zu klein (128 Byte) für den längeren
  Fahrbefehl. Er ist jetzt 250 Byte groß, und eine Prüfung beim Kompilieren verhindert
  den Fehler künftig.
- Behoben: Eine Lok, die noch nach der Zentrale sucht, wird nicht mehr als „Online“
  angezeigt. Vorher reichte es, dass ihre Suchmeldungen über einen Nachbarkanal ankamen.
- **Stop** setzt jetzt auch den Regler auf 0, in der Zentrale und sofort in der Anzeige.
  Noch wartende Reglerbefehle werden verworfen. Die Lok bremst ab dem Moment des
  Drückens über die Bremszeit. Vorher blieb der Regler z. B. auf 100 % stehen, und man
  sah kaum, dass etwas passiert.
- Neu gekoppelte Loks bekommen die Standardwerte für Anfahren, Bremsen und PWM. Vorher
  stand dort 0.
- Startseite: **„+ Hinzufügen“** statt „+ Lok hinzufügen“. Der Knopf bietet Lok, Weiche
  und Weichenmodul zur Auswahl.
- Lok: Der serielle Befehl `trace` schreibt die Rampe alle 100 ms mit (zur Fehlersuche).
- Wird ein Slave entfernt, wird der Befehl nur noch einmal ausgeführt, auch wenn er
  mehrfach ankommt.
- Nach einem Firmware-Update der Zentrale lädt sich eine offene Seite von selbst neu.
  Erkannt wird das über die Build-Kennung in `/api/state`. Die Seite wird außerdem nicht
  mehr zwischengespeichert (`no-store`).
- **Protokoll v7** (der Fahrbefehl ist länger geworden): Zentrale und alle Slaves müssen
  dieselbe Version haben.

**Protokoll v6** (inzwischen v7, siehe oben)**:** Fahrbefehl und Status enthalten die Zusatzfunktionen. **Zentrale und
alle Slaves müssen auf 0.2.0-beta aktualisiert werden**, ältere Versionen verstehen sich
nicht mit dieser.

## 0.1.1-beta (2026-11-22)

**Darstellung**
- Neue Akzentfarbe **LGB-Rot** statt Grün, dazu Grautöne: hellgrau im hellen und
  anthrazit im dunklen Modus.
- Auswahl unter ⚙ Einstellungen → Darstellung: **System / Hell / Dunkel**. Die Wahl wird
  pro Handy bzw. PC im Browser gespeichert.
- Nothalt-Knöpfe haben jetzt einen **gelben Not-Aus-Ring** und heben sich damit klar vom
  LGB-Rot ab.
- „Online“ und der Verbindungspunkt bleiben **grün**, weil Grün hier „in Ordnung“ bedeutet.
- Die Notfall-Seite der Slaves nutzt dieselben Farben und folgt der Systemeinstellung.

Keine Änderungen an Funk, Sicherheit oder Steuerung gegenüber 0.1.0-beta.

## 0.1.0-beta (2026-11-16)

Erste Beta. Kompiliert mit dem Paket „esp32“ von Espressif 3.0.7 für „WEMOS D1 MINI
ESP32“. Die Weboberfläche ist gegen eine Simulation getestet. **Auf Hardware noch nicht
getestet.**

**Zentrale**
- Ersteinrichtung über das WLAN „Gartenbahn-Setup“. Das WLAN-Passwort wird doppelt
  eingegeben, das Heimnetz ist optional.
- Weboberfläche ohne Cloud, mit Fahrbetrieb, Weichen, Einstellungen, Hilfe und
  Ereignisprotokoll.
- Weichen an der Zentrale (bis 14) und an bis zu 4 Weichenmodulen (je bis 14).
  - Pins mit Warnhinweis änderbar.
  - Schalter Links/Rechts mit gespeicherter Stellung.
- Firmware-Updates im Browser, für die Zentrale und die Slaves.

**Slave (Lok & Weichenmodul)**
- Ein gemeinsamer Sketch. Die Rolle wird beim Koppeln gewählt.
- Lok: Rampe, Stop mit Rampe, Nothalt pro Lok und für alle, Failsafe nach 2 s,
  Sperre nach Funkverlust, Pins im Browser änderbar.
- Sucht die Zentrale auf allen Kanälen. Ohne Zentrale öffnet er nach 2 Minuten ein
  Notfall-WLAN.

**Sicherheit**
- Zufälliger Funk-Schlüssel pro Anlage. Alle Pakete sind signiert und gegen Wiederholung
  geschützt.
- Beim Koppeln wird der Schlüssel per X25519-Austausch übertragen.
- Der Schlüssel ist änderbar: zufällig oder aus einem eigenen Passwort, doppelt
  eingegeben.
- Passwörter und Schlüssel liegen verschlüsselt im Flash, an den Chip gebunden.
- Keine öffentlichen Standard-Passwörter mehr nach der Einrichtung. OTA und Notfall-WLAN
  nutzen das WLAN-Passwort der Anlage.

**Gegenüber den alten Arduino-Cloud-Sketches behoben**
- Beim Start lagen alle Weichenspulen dauerhaft an Strom.
- Weiche 2 hat D1 statt D2 geschaltet.
- Die Rampe funktionierte nur zufällig über die serielle Ausgabe.
