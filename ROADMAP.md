# Gartenbahn – Roadmap

Ideen und geplante Schritte, die über die aktuelle Version hinausgehen.
Stand: 2026-12-31, aktuelle Version: `1.2.0`

## 1. Hardware-Test (läuft)

Erst wenn das auf echten Boards funktioniert, geht es mit den nächsten Punkten weiter.
Getestet wurde bisher auf dem Schreibtisch, ohne Motor und ohne Relais. Geprüft sind die
Logs und die Pins.

- [x] Zentrale per USB flashen (Partition Scheme „Minimal SPIFFS (Large APPS with OTA)“)
- [x] Ersteinrichtung: Setup-WLAN, Passwort doppelt, Heimnetz (Router auf Kanal 12)
- [x] Weichen an der Zentrale, Relais ohne Weichenantriebe (0.4.0-beta): alle 7 Weichen
      Links/Rechts, Umschaltrelais bei Rechts, nach Neustart alle auf Links
- [x] Weichen an der Zentrale mit echten Weichenantrieben: Weiche 1 und 2 schalten einwandfrei
      (0.5.0-beta, 2026-12-04)
- [ ] Weichen 3–7 mit echten Antrieben, sobald angeschlossen
- [x] 0.5.2-beta per Update-Paket auf Zentrale, Harzer und Mallet eingespielt (2026-12-04)
- [x] 0.5.2-beta Abschlusstest: Handy und Laptop gleichzeitig bedient, erfolgreich
- [x] **Behoben in 0.5.2-beta:** Lasttest an der echten Zentrale mit 0 Ausfällen bei 2, 3 und
      5 gleichzeitigen Anfragen (40/60/100 Anfragen). Eine stumme Verbindung kostet nur noch
      0,3 s statt 5 s. Funk und Loks liefen dabei ohne Unterbrechung weiter. Ursache und Messungen:
- [x] Abgebrochene Abfragen (bis 20 %) liegen **nicht am WLAN**, sondern am Webserver der Zentrale
      (Gegenprobe 2026-12-04):
      - Ping 0 % Verlust. Allein: 80 von 80 Abfragen ok. Mit zwei weiteren Abfragern: 10 % abgebrochen.
      - Die Zentrale setzt die Verbindung etwa 40 ms nach dem Aufbau zurück, bevor sie antwortet.
      - Ursache: Sie bedient nur eine Anfrage zur Zeit, und die Warteschlange für neue Verbindungen
        ist klein.
      - Mögliche Abhilfe: größere Warteschlange, Verbindungen offen halten, Änderungen an die Seite
        schicken statt sekündlich abfragen.
      - Genaue Messung mit 0.5.1 (ESP32-Kern 3.0.7): Von 2 gleichzeitigen Anfragen wird fast immer
        eine nicht bedient und zurückgesetzt, sobald die erste fertig ist (11 von 20). Bei 3 sind es
        21 von 30, bei 5 sind es 30 von 50. Eine offene, stumme Verbindung blockiert die Zentrale ca. 5 s.
      - Neuer ESP32-Kern 3.3.2 getestet (eigener Ordner `Arduino15-core33`): **schlechter**.
        Gleichzeitige Anfragen bekommen gar keine Antwort mehr (18 von 20 / 30 von 30 / 50 von 50),
        danach hing die Zentrale komplett und brauchte einen Neustart per Strom. Zurück auf
        0.5.1-beta. Wir bleiben bei Kern 3.0.7, die Lösung muss in den eigenen Code.
      Im selben Test meldete der Harzer im Stand zweimal kurz „Gesperrt“ (22:46:39 und
      22:46:42). Er hatte also über 2 s keinen Funkbefehl erhalten. Klären, ob das am Funk liegt
      (Kanal 11, Störungen) oder an Pausen der Zentrale. Während der Fahrt würde die Lok dadurch
      ruckartig halten.
- [ ] Einrichtungsassistent: Hinweis, dass das Gerät im WLAN „Gartenbahn-Setup“ bleiben muss
      (Laptop und Handy wechseln sonst ins Heimnetz zurück und das Speichern schlägt fehl)
- [x] Lok flashen und koppeln (erster echter Test des Schlüsselaustauschs X25519)
- [x] Flasher (0.3.0-beta): Lok per „Aktualisieren“ aus Chrome, Kopplung bleibt erhalten
- [x] Flasher: Lok per „Neu einrichten“ (Board löschen) und neu koppeln
- [x] Flasher: Zentrale „Neu einrichten“ (Board der DieselLok als Test-Zentrale, 0.4.0-beta)
- [x] Fahren: Rampe (jetzt einstellbar), Stop, Nothalt pro Lok, Licht, PWM-Frequenz
- [x] Nothalt für alle (Knopf oben): Harzer aus 60 % sofort auf 0, ohne Rampe (0.4.0-beta)
- [ ] Zusatzfunktionen mit echter Last
- [x] Failsafe: Zentrale ausschalten → Lok hält sofort, verbindet sich danach wieder und bleibt stehen
      (wiederholt mit echtem Motor, Harzer mit TB67H420, 0.4.0-beta)
- [x] Funkabriss bei laufender Zentrale (Lok stromlos bei 30 %): Die Zentrale setzt die Lok
      beim Verbindungsverlust selbst auf 0, nach der Rückkehr bleibt die Lok stehen (0.4.0-beta)
- [ ] Kurzer Funkabriss zwischen 2 und 2,5 s (Lok-Failsafe greift, die Zentrale hält die Lok
      noch für online): Hier muss die Sperre der Lok greifen. Nur mit einer Test-Firmware
      gezielt prüfbar.
- [ ] Notfall-WLAN der Lok nach 2 Minuten ohne Zentrale
- [x] Weichenmodul koppeln und Weichen darüber schalten (IO4, IO14, Links/Rechts)
- [x] Mit Motor an echter Hardware: Harzer (Pololu TB67H420, IN1/IN2/PWM an IO22/21/17),
      Licht, vorwärts/rückwärts 20 %, Rampen, Stopp, Nothalt, Failsafe – aufgebockt
- [x] Lok von alter auf neue Zentrale umziehen: per USB `reset`, danach neu koppeln
- [x] Fahrt auf dem Gleis unter Last (2026-12-04, Harzer, 0.5.0-beta): 1–100 % vorwärts und
      rückwärts, Stop-Rampen, 13 min ohne „Gesperrt“ oder Funkabbruch. Bedienung am Laptop und am
      Handy gleichzeitig ohne Probleme
- [x] 0.5.0-beta per Update-Paket auf Zentrale und Harzer eingespielt
- [x] Anfahrleistung beim Harzer: 20 %, die Lok fährt jetzt schon bei 1 % am Regler los
- [x] 0.5.0-beta auf Hardware: Stop (Rampe ca. 1,5 s) und Nothalt pro Lok und für alle bei etwa 7 %
      verlorenen Abfragen, jedes Mal gehalten. Zentrale ca. 65 s stromlos während der Fahrt: Lok
      gesperrt und stehen geblieben, danach „NOTHALT erneut senden“ angekommen
- [x] Rote Warnung bei verlorenem Stop: erscheint, verschwindet nach „NOTHALT erneut senden“
- [ ] Verbindungsanzeige (grün/gelb/rot) bewusst beobachten
- [x] 0.5.1-beta auf Hardware (2026-12-04): Update-Paket in einem Durchlauf eingespielt.
      Der Regler bleibt beim Losfahren auf dem eingestellten Wert. Lange Protokolleinträge sind
      vollständig.
- [ ] Funk-Schlüssel wechseln, auch mit einem ausgeschalteten Gerät (muss sich danach neu koppeln lassen)
- [x] Firmware-Update über die Zentrale: Zentrale und Slaves mit Update-Paket (0.4.0-beta)
- [ ] „Alles aktualisieren“ einmal komplett vom Handy aus durchklicken
- [x] 1.1.0 (2026-12-31) mit Test-Zentrale und Testlok: Pin-Auswahl beim Koppeln und eigene
      Funktionsnamen getestet. Update von 1.0.0 auf 1.1.0 über die Weboberfläche: Zentrale und
      Lok in einem Durchlauf, Kopplung, Pins und Zusatzfunktion blieben erhalten
- [x] 1.2.0 (2026-12-31), Update direkt von GitHub mit Test-Repository: verändertes und unsigniertes
      Paket abgelehnt, korrektes Paket auf Zentrale und Testlok installiert (rund 85 s), Rückfall
      auf die vorherige Version nach absichtlichem Absturz
- [ ] Erstes echtes Update über GitHub (von 1.2.0 auf die nächste Version)
- [ ] Zentrale hing einmal in einer Neustart-Schleife (Test-Zentrale am USB des Laptops,
      vermutlich Stromversorgung). Beobachten, ob das mit gutem Netzteil wieder vorkommt
- [ ] Reichweite im Garten messen, Funklöcher über das Ereignisprotokoll finden

## 2. Veröffentlichung auf GitHub

- [x] Veröffentlicht am 2026-12-04: https://github.com/timstent/Gartenbahn (öffentlich),
      Release `v1.0.0` mit Flasher und Update-Paket. Lokales Repository: `Gartenbahn\repo`
- [x] Lizenz **GPL-3.0** (`LICENSE`)
- [x] `.gitignore`, kurze englische Zusammenfassung in der README
- [ ] README mit Fotos und Schaltplan
- [ ] GitHub Action: bei jeder Änderung beide Sketches automatisch kompilieren; bei einem
      Release die `.bin`-Dateien anhängen
- [x] Erste öffentliche Version `1.0.0`
- [x] Version `1.1.0`: Pin-Auswahl beim Hinzufügen einer Lok, eigene Namen für Zusatzfunktionen
- [x] Version `1.2.0`: signiertes Update direkt von GitHub, Start auf Probe mit Rückfall

## 3. Updates über GitHub

- [x] Zentrale prüft auf Knopfdruck über das Heimnetz, ob ein neueres Release existiert (1.2.0)
- [x] Anzeige der neuen Version in der Weboberfläche (1.2.0)
- [x] Zentrale- und Slave-Firmware in einem Schritt herunterladen und installieren, nur mit gültiger
      Signatur (1.2.0)

## 4. Reichweite erhöhen

Je nach Ergebnis des Reichweitentests, vom einfachsten zum aufwendigsten:

1. **ESP-NOW Long Range:** Langstrecken-Funkmodus des ESP32 für den Funk zwischen
   Zentrale und Slaves. Er erreicht ein Mehrfaches der normalen Reichweite. Das
   Gartenbahn-WLAN für Handys bleibt normal, weil Handys den Modus nicht unterstützen.
2. **Externe Antenne:** Board mit ESP32-WROOM-32**U** (Antennenanschluss), vor allem für
   die Zentrale an einem guten Platz.
3. **Weichenmodule als Verstärker (Repeater):** Sie stehen fest und haben Dauerstrom.
   Sie senden Befehle der Zentrale und Meldungen der Loks einmal weiter.
4. **Mesh:** Auch Loks leiten Pakete weiter.
   - Sprungzähler, z. B. höchstens 3 Sprünge, damit Pakete nicht endlos kreisen.
   - Die Sicherheit bleibt erhalten: Pakete sind signiert und werden unverändert
     weitergeleitet. Doppelte Pakete werden schon heute anhand der laufenden Nummer
     verworfen.
   - Die Weboberfläche zeigt an, ob ein Gerät direkt oder über ein anderes verbunden ist.
   - Der Failsafe (Halt nach 2 s) muss auch bei abreißender Kette sicher greifen.

## Aktuelle Grenzen (bewusst so gewählt, bei Bedarf anhebbar)

| Was | Maximal |
|---|---|
| Loks | 16 |
| Weichenmodule | 4 |
| Weichen an der Zentrale / pro Modul | 14 / 14 |
| Weichen insgesamt | 48 |
| Handys/PCs gleichzeitig im Gartenbahn-WLAN | 10 |
