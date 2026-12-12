# HAVEN B3Z – v140 / 0.2.8 – Funktionstest (isolierter Prüfstand)

**Status:** letzter vorgesehener Software-Testkandidat, keine Produktionsfreigabe. Dieses Paket ist für einen einzelnen B3Z mit getrennten Lasten und geeigneter unabhängiger Ausgangsüberwachung bestimmt. Die elektrische Eignung für Motorlasten ist nicht nachgewiesen. Vorherige erfolgreiche motorseitige Funktionstests des Anwenders werden nicht als elektrische Freigabe gewertet.

## Paket
- HAVEN-B3Z-FULL-GPIO-v140.zigbee (Custom-to-Custom, 4417 / 48000 / 140)
- haven_b3z_v140.mjs (eigenständiger Zigbee2MQTT-Converter)
- SHA256SUMS, SHA512SUMS, SOURCE-COMMIT
- Modell HAVEN-B3Z-FULL-GPIO, Firmware 0.2.8
- Kein globaler OTA-Index. Keine Stock-Konvertierung. Nur gezieltes Update des vorhandenen v139-Testgeräts auf isoliertem Prüfstand.
- Die neue Definition hat OTA deaktiviert; eine spätere gezielte Freigabe des OTA-Mechanismus für eine weitere Version ist separat erforderlich.

## Funktionsabnahme
Vor dem Update Lasten spannungsfrei trennen lassen, Automationen für das Testgerät deaktivieren und eine Wiederherstellungsmöglichkeit sicherstellen. Altes OTA und bisherigen Converter aufbewahren. Alte v139-Parameter werden nicht übernommen.

| ID | Prüfung | Erwartung |
|---|---|---|
| F01 | OTA v139 -> v140; Converter und Geräteinformationen | 0.2.8 / 140, neues Modell, eine Cover-Entität |
| F02 | Initialzustand | beide Ausgänge AUS, commissioned=no, Position unbekannt; keine Bewegung bei unkonfiguriertem Gerät |
| F03 | Prüfstand-Fahrzeiten setzen, z.B. 12 s auf, 16 s ab, 20 s Maximum; apply_settings=apply | applied-Werte korrekt; settings_storage=stored; settings_pending=no |
| F04 | Referenz closed setzen, AUF und AB vollständig prüfen | jeweils nur ein Ausgang, Abschaltung nach eingestellter Fahrzeit, Position 100/0 Prozent |
| F05 | Ziel 25 / 50 / 75 Prozent | Zeitanteil und gemeldete Position plausibel |
| F06 | STOP über Zigbee/HA während Fahrt | beide Ausgänge AUS, Zwischenposition bleibt bekannt |
| F07 | Richtungswechsel und Wiederholbefehle | mindestens 1 s befohlene Ausschaltzeit, keine Verlängerung durch identischen Fahrbefehl |
| F08 | Wandtaster AUF/AB, Stopp durch weiteren Tastendruck | erwartete Richtungen und STOP |
| F09 | Beide Eingänge gleichzeitig / gehalten beim Neustart | keine gleichzeitige Ansteuerung, definierte Freigabe nach stabiler Loslassphase |
| F10 | switch_reversal und motor_reversal jeweils separat anwenden | unabhängig wirksam; Motorumkehr macht Position unbekannt |
| F11 | Ungültiges Zeitverhältnis oder Änderung während Fahrt | kein Übernehmen ungültiger oder unzulässiger Konfiguration |
| F12 | Neustart nach STOP | Einstellungen erhalten, Position unbekannt, Ausgänge AUS, kein automatisches Wiederanfahren |
| F13 | Referenz unknown, Zielposition anfordern | Zielpositionsfahrt abgelehnt bis explizite Referenz gesetzt |
| F14 | Home Assistant Anzeige und Aktualisierung | Cover sowie Konfigurations- und Diagnosewerte plausibel |

Die angegebenen Prüfstandszeiten sind keine Motorlaufzeit-Empfehlungen. Die Positionsanzeige ist eine Zeitabschätzung, keine physische Rückmeldung. Das konfigurierte Maximum ist eine softwareseitige Begrenzung, keine unabhängige Hardware-Schutzfunktion. Bei unerwartetem Ausgangszustand Prüfung abbrechen und Versorgung sicher abschalten. Keine Aussage über Relaiskontaktüberschneidung ohne geeignete physische Messung.

Erst die dokumentierte Geräteabnahme entscheidet über die Software-Freigabe. Die Eignung der Ausgangsstufe für einen Motor bleibt separat zu beurteilen.
