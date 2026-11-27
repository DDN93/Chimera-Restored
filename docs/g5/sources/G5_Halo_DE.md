# G5 — Chimera Restored im Spiel

Halo Custom Edition Restored · Portable r220-Ausgabe · Build vom 27. November 2026

Öffne das Menü im Spiel, passe Schriften, Sicht und HUD an und verwende die Kampagnenwerkzeuge. G1 erklärt die Grundlagen von Chimera. G2 behandelt die Konsole und DevMode ausführlicher.

## 01 · Menü öffnen und Version prüfen

### Das Menü aufrufen

**Vorbereitung**

- Wähle ein Spielerprofil und lade die Szene, in der du Änderungen sehen möchtest.
- Schließe die Konsole.

1. Drücke im Halo-Fenster **Strg+F10**.
2. Wähle **Fonts**, **Visual**, **Cheats** oder **Maps**.
3. Halte den Mauszeiger über ein Steuerelement, um die Hilfe dazu zu lesen.
4. Schließe das Menü mit **Esc** oder **Strg+F10**.

> **Ergebnis:** Nach dem Schließen übernimmt Halo wieder die Spielsteuerung.

**Wiederherstellen:** Verwende vor dem Speichern die Rückgängig-Funktion unter Fonts oder Visual. Die benutzerdefinierten Spartan-Werte werden automatisch gespeichert.

### Die DLL identifizieren

Wenn unter `[halo]` die Option `console=1` gesetzt ist, öffne die Konsole und gib den folgenden Befehl ein.

```text
chimera
```

Chimera zeigt seine Versionskennung an. Mehrere Builds können dieselbe Kennung haben. Vergleiche den SHA-256-Wert von `strings.dll` mit der Prüfsumme im Chimera-Paket, um die Datei eindeutig zu identifizieren.

Alle sieben Regler bleiben bei **Compact -** und **Expand +** sichtbar. Klicke auf einen Wert, um ihn einzugeben. Ziehe die rechte untere Ecke, um die Größe des Menüs zu ändern.

## 02 · Schriften und Sprachvorgaben

Wenn die INI noch nicht initialisiert ist, wendet Chimera beim ersten Start mit unterstützter Sprache und passendem Bildformat die Vorgabe an und speichert sie als Grundlage für manuelle Änderungen. Bei weiteren Starts bleiben deine gespeicherten Werte erhalten.

Die automatische Initialisierung gilt nur für erkannte Originalkarten und Original-UI. Bei unbekannten angepassten Karten oder UI bleiben native Schriften geschützt und die INI wird nicht automatisch initialisiert. Lies vor dem Aktivieren einer Ersetzung Kapitel 09.

### Eine Schriftkategorie anpassen

1. Öffne **Strg+F10 → Fonts** und wähle mit **<** oder **>** die Kategorie.
2. Wähle **Manual**, um die Vorschau zu bearbeiten. **Reload fonts from INI** lädt die gespeicherten Werte.
3. Aktiviere **Highlight**, um sichtbare Texte der ausgewählten Kategorie hervorzuheben.
4. Ändere einen Wert nach dem anderen. Unter **Loaded** steht die tatsächlich geladene Schrift.
5. Übernimm das Ergebnis mit **Save all fonts** in der unteren Zeile. Daneben stehen **Reload fonts from INI** und **Undo & close**.

| Steuerelement | Funktion |
| --- | --- |
| **All text preview** | Schaltet alle Texte zwischen Original- und Ersatzschriften um. Die Werte der Kategorien bleiben gespeichert. |
| **Replace this category** | Schaltet nur die ausgewählte Kategorie um. |
| **Font family / Auto-match font family** | Suche eine Schrift mit Vorschau oder lasse Chimera eine passende Ersatzschrift zuordnen. |
| **Size, Character width, Font weight** | Größe, Breite und Strichstärke der Ersatzschrift. **Character width 0** wählt die Breite automatisch. |
| **Horizontal/Vertical offset, Shadow horizontal/vertical** | Verschieben Text und Schatten. |
| **Reload this category** | Setzt die gewählte Kategorie auf ihre gespeicherten Werte zurück. |
| **Apply & save preset** | Übernimmt die Vorgaben der geladenen Sprache für alle sechs Kategorien und schreibt sie in die INI. |

> **Ergebnis:** Die Vorschau reagiert sofort. **Save all fonts** speichert die Werte in `chimera.ini`.

**Wiederherstellen:** **Undo & close** verwirft Änderungen seit der letzten Speicherung. **Reload fonts from INI** liest die Werte für den manuellen Modus erneut ein. Sichere die INI, bevor du mit **Apply & save preset** alle Kategorien überschreibst.

## 03 · Sichtfeld, Bildrate und HUD

### Die Ansicht einstellen

1. Öffne **Strg+F10 → Anzeige → HUD**.
2. Wähle das automatische Sichtfeld, das Sichtfeld des Spiels oder einen manuellen Wert zwischen **30 und 150 Grad**.
3. Wähle ein Breitbild-HUD-Layout. Bei aktivem HUD-Schriftensystem ist **Aus** nicht verfügbar. **Waffen-FOV fixieren** hält das Sichtfeld des Waffenmodells bei Änderungen des Kamera-FOV stabil.
4. Unter **Bildrate (FPS)** kannst du den Zähler einschalten und ein Limit zwischen **30 und 1000 FPS** setzen. Treiber und VSync können die Bildrate zusätzlich begrenzen.
5. Wähle **INI speichern** in der unteren Zeile einer der beiden Anzeigeseiten.

### Das HUD positionieren

Öffne **Anzeige → HUD**. **Restored** verwendet horizontale und vertikale Ränder von **32/24**, **OG Xbox** von **48/36** und **PC** von **8/8**. Stelle die Ränder unter **Manuell** in HUD-Einheiten ein. Hilfslinien und HUD-Sichtbarkeit gelten für die laufende Sitzung. Ein frisch entpacktes Paket startet mit **Restored**.

> **Ergebnis:** Beim nächsten Start lädt Chimera die Abschnitte `[visual]` und `[hud_layout]`. Auflösung und Bildwiederholrate stehen unter `[video_mode]`.

**Wiederherstellen:** **Änderungen zurück** stellt die zuletzt gespeicherten oder geladenen Werte wieder her. **INI laden** liest die Datei erneut ein. Beide Schaltflächen stehen unten auf jeder Anzeigeseite.

## 04 · Kampagne, Spartan und Energieschilde

### Spartan-Effekte einstellen

1. Öffne im Spiel **Strg+F10 → Cheats → Spartan**.
2. Wähle **Original**, **Books preset** oder **Custom**. Books lädt feste Werte. Sobald du einen davon änderst, wechselt das Menü zu Custom.
3. Stelle Nahkampfschaden und Stoßkraft getrennt ein. Unter **Overshield boosts >** legst du zusätzliche Effekte für die Dauer des Überschilds fest.
4. Schließe das Menü, um weiterzuspielen.

| Steuerelement | Funktion |
| --- | --- |
| **Gentle push** | Fügt Nahkampftreffern einen leichten Stoß hinzu. |
| **Launch on kill / Launch every hit** | Schleudert Ziele beim tödlichen Treffer beziehungsweise bei jedem Treffer weg. |
| **Melee instant kill** | Erhöht den Nahkampfschaden bei geeigneten Zielen stark. Regeln und Immunitäten des Spiels gelten weiterhin. |
| **Melee energy shields** | Ein Spieler zu Fuß kann aufgestellte Covenant-Energieschilde durch Nahkampftreffer vorübergehend ausschalten. |

### Aufgestellte Energieschilde ausschalten

**Books preset** aktiviert die Option. Unter **Custom** lässt sie sich separat umschalten. Ein Treffer gegen einen unterstützten Schild verursacht **70 %** des Nahkampfschadens der geführten Waffe, anschließend gilt der Spartan-Multiplikator. Im Test auf `b30` mit ausgerüstetem Plasmagewehr und voll geladenem Schild waren **3 Treffer bei 1×**, **2 unter Books** und **1 bei 3×** nötig. Der Schild lädt sich wieder auf. Die Trefferzahl hängt von Waffe und Ausgangslage ab.

> **Ergebnis:** General und Spartan stehen in der Kampagne und in nicht öffentlichen LAN-Partien zur Verfügung, die du alleine hostest. Custom speichert seine Werte unter `[spartan_custom]`. Das Spiel startet in **Original**.

**Wiederherstellen:** Setze Spartan mit **Original** zurück. **General → Disable cheats** setzt die Cheat-Schalter zurück. Freie Kamera, Drahtgitter und Spieltempo setzt du über ihre eigenen Steuerelemente zurück. Bereits erzeugte Objekte bleiben in der Karte.

### Eine Karte erkunden

**Maps → Play maps** lädt installierte Kampagnenkarten. Wähle vorher ein Profil und speichere den Spielfortschritt. Unter **Cheats → Camera** findest du die freie Kamera und die Drahtgitteransicht. Beide funktionieren auch in einer allein gehosteten lokalen Partie. Der Teleport zur Kamera ist der Kampagne vorbehalten.

**Cheats → General → Game speed** ändert das gesamte Spieltempo einschließlich der Spielfigur. Ein Klick auf den mittleren Wert stellt **1×** wieder her.

## 05 · Zeitlupe

Die Zeitlupe verlangsamt vorübergehend das gesamte Spiel samt Spielfigur. Sie steht in der Kampagne und in nicht öffentlichen LAN-Partien zur Verfügung, die du alleine hostest.

Sobald ein weiterer Spieler beitritt oder die LAN-Partie öffentlich wird, verwirft Chimera ausstehende Spawns und setzt seine vorübergehenden Effekte zurück. Bereits erzeugte Objekte und Schaden bleiben bis zum Zurücksetzen der Karte bestehen.

### Zeitlupe einschalten und eine Taste zuweisen

1. Öffne **Strg+F10 → Cheats → Slow motion**. Klicke zum Einschalten auf **Zeitlupe: AUS**.
2. Klicke auf **Taste zuweisen** und drücke eine freie Taste. Für **Strg** oder **Umschalt** drückst du die Taste allein und lässt sie wieder los. **Esc** bricht die Zuweisung ab. **Taste entfernen** löscht die aktuelle Belegung.
3. Stelle die Werte mit **−** und **+** ein. Änderungen werden sofort unter `[focus]` in `chimera.ini` gespeichert.

| Steuerung | Bereich und Standardwert |
| --- | --- |
| **Dauer** | **2,5 bis 10 s** Echtzeit bei voller Ladung, in Schritten von **0,5 s**. Standard **2,5 s**. |
| **Tempo** | **0,10× bis 0,95×** in Schritten von **0,05×**. Standard **0,75×**. |

Der Faktor gilt für das aktuelle Spieltempo. Bei **1×** halbiert die Einstellung **0,50×** das Tempo. Die tatsächliche Untergrenze ist **0,10×**. Für den Start muss das Spieltempo darüber liegen.

### Starten, beenden und aufladen

Schließe das Menü und drücke beim Spielen die zugewiesene Taste. Bei sichtbarem HUD erscheinen die blaue Uhr und die Ladeleiste in Originalmissionen unter der Schildanzeige. Bei anderen HUDs stehen sie unten in der Mitte. Drücke die Taste erneut, um die Zeitlupe zu beenden und die Restladung zu behalten. Das vorherige Tempo kehrt zurück, sobald du die Zeitlupe beendest, die Ladung ausgeht, du das Menü öffnest oder pausierst. Bei ausgeschaltetem Effekt lädt sich eine leere Leiste in **20 s** aktiver Spielzeit auf. Beim Ändern der Dauer bleibt der Füllstand in Prozent erhalten.

Mit **Signale: AN** hörst du beim Start und beim Ende der Zeitlupe im Spiel einen Ton.

**Rückkehr:** Klicke auf **Zeitlupe: AN**, um die Funktion auszuschalten. Deine Taste und Einstellungen bleiben gespeichert.

**Signale** steuert die Töne der Zeitlupe. **Randlicht** färbt den Bildschirmrand blau. **Weltklang: Leise** dämpft versuchsweise bestimmte Spielgeräusche während der Zeitlupe.

## 06 · Konsole und Kartendownloads

### DevMode prüfen

Fonts und Visual funktionieren bei ausgeschaltetem DevMode. Prüfe den aktuellen Zustand, bevor du ihn änderst. Das portable Paket enthält eine DevMode-Voreinstellung.

```text
chimera_devmode
chimera_devmode 0
```

> **Ergebnis:** Die erste Zeile zeigt den Zustand an, die zweite schaltet DevMode aus. Chimera speichert die Einstellung unter `preferences.txt`.

**Wiederherstellen:** Verwende `chimera_devmode 1`, wenn du die Entwicklerbefehle wieder brauchst.

### Eine fehlende Karte herunterladen

Tritt dem Server wie gewohnt bei. Chimera zeigt den Fortschritt im Spiel. Kann die Standardquelle die Karte nicht liefern, prüft Chimera alternative Quellen und vor der Installation die gefundene Datei. Ist keine verwendbare Kopie verfügbar, erscheint eine Fehlermeldung.

Standardmäßig speichert das portable Paket Karten unter `My Games\Halo CE\chimera\maps`. Der Schlüssel `download_map_path` unter `[halo]` kann den Ordner ändern. `map_fallback.log` liegt im Chimera-Datenordner. Um die Alternativquellen zu deaktivieren, setze bei geschlossenem Spiel `enabled=0` in der optionalen Datei `map_fallback.ini` neben dem Log.

Fallback-Vorgaben und der HaloNet-Kartenindex sind in der DLL enthalten. Externe Konfigurations- und Indexdateien sind optionale Ergänzungen, keine Installationsvoraussetzung. MAP, ZIP, RAR/RAR5 und 7z werden vor der Installation geprüft; fehlende oder ungültige Karten werden abgewiesen.

Für Karten im signierten Index kann Chimera beim Serverbeitritt die genaue Version per BitTorrent laden. Kapitel 11 und 12 erklären manuelle Downloads und P2P.

## 07 · Dateien, Aktualisierung und Rückkehr

| Datei oder Ordner | Inhalt |
| --- | --- |
| `strings.dll` neben `haloce.exe` | Chimera-Build für den Client. |
| `chimera.ini` | Einstellungen für Schriften, Ansicht und Spartan Custom. |
| `fonts` | Die Ersatzschriften des portablen Pakets. |
| `My Games\Halo CE` | Profile und Spielstände am Standardort des Pakets. |
| `My Games\Halo CE\chimera\preferences.txt` | Gespeicherte Client-Befehlseinstellungen. |

### Chimera aktualisieren oder zurücksetzen

1. Beende Halo und sichere DLL, INI, Schriften und Profile.
2. Vergleiche den SHA-256-Wert der neuen DLL mit der Prüfsumme im Chimera-Paket.
3. Kopiere die DLL neben die ausführbare Datei des Clients. Behalte deine INI und dein Profilverzeichnis.
4. Starte Halo und prüfe zunächst eine Änderung im Menü.

**Wiederherstellen:** Beende Halo und stelle die betroffenen Dateien aus der Sicherung wieder her. Berücksichtige INI und Schriften, falls du sie geändert hast. Halte die Dateien des Dedicated Servers getrennt.

## 08 · Technische Hinweise

Dieser Leitfaden beschreibt den Chimera-Restored-Build vom 27. November 2026 für die portable r220-Ausgabe. Englische Schaltflächennamen im Leitfaden erleichtern das Wiederfinden im Menü. README und DLL-Dokumentation enthalten Build- und Prüfinformationen. G1–G4 erklären Chimera-Befehle, die Halo-Konsole und den Dedicated Server.

Erkannte Schriftgrafiken der Originalmenüs und Titel werden zur Laufzeit samt Leuchteffekt restauriert, ohne Karten oder Klickflächen zu ändern. Deine Fonts-Einstellungen bleiben davon getrennt. Grafiken einer angepassten UI werden nicht pauschal ersetzt. F1/F2-Überschriften des Clients folgen der geladenen Sprache; F2 passt die Spalten an. Vom Server gelieferte Nachrichtentexte werden nicht übersetzt.

## 09 · Eigene Karten, UI und Schriftschutz

### Installierte Einzelspielerinhalte laden

Öffne **Strg+F10 → Maps → Play maps**. Wähle **Campaigns**, **Firefight** oder **Other levels**, klicke auf **Refresh**, wähle Gruppe und Mission und bestätige **Load selected**. Wähle zuvor ein Profil; ungespeicherter Fortschritt kann verloren gehen. Dabei werden keine Cheats aktiviert.

Der Browser sucht gültige Einzelspielerkarten im Haupt- und konfigurierten Downloadordner. Multiplayer-, UI- und Ressourcenkarten sind ausgeschlossen. Nicht zugeordnete Einzelspielerkarten stehen unter **Other levels**. Eine optionale lokale `custom_content.json` neben `chimera.ini` kann Kampagnen- oder Firefight-Gruppen und eine ausdrückliche Missionsreihenfolge definieren. Fehlende Missionen sind nicht ladbar. Dateinamen allein kennzeichnen kein Firefight; der Browser lädt keine Kampagnen herunter.

Missionsübergänge bleiben Aufgabe der Mod-Skripte. Ein universelles Missionsende oder eine erratene Folgemission gibt es nicht. Nutze die Auswahl, wenn die Mod manuelles Laden verlangt. Ressourcendateien müssen zur Shared- oder English-Individual-Ausgabe passen. Chimera ersetzt keine OpenSauce/YELO- oder SPV3-Anforderungen.

### Eigene Schriften und optionale Universal UI

Unbekannte Inhalte behalten native Schriften. **Maps → Play maps → Eigene Fonts: Geschützt** erlaubt die Ersetzung nur für die aktuelle Karte mit manuellen INI-Werten. Ein Kartenwechsel setzt die Erlaubnis zurück. **Auto-match font family** benötigt weiterhin eine erkannte Schrift. Bei unbekannten Schriften Match ausschalten und Family manuell wählen. Gespeicherte Vorgaben bleiben erhalten.

Nur English Individual enthält die inaktive **Universal UI 1.1** unter `Optional Add-ons`. Das englische PDF erklärt Sicherung und manuelles Installieren von `maps/ui.map`. Standardmäßig bleibt die Original-UI aktiv. Schaltflächen und „Coming Soon“ stammen unverändert aus 2014; aktuelle Links ändern sie nicht. Nutze **Maps → Play maps** für spätere kompatible Karten. Eigene Missionen sind nicht enthalten.

## 10 · Optionale Sicherung von offiziellem Chimera

Chimera Restored bleibt standardmäßig aktiv. Die unveränderte **offizielle Chimera-DLL 1.0.0r1326** (1. November 2026) dient als Vergleich oder Alternative, mit Original-Lizenz und README. Das ZIP enthält nur diese drei Dateien, keine Standard-INI und keine Schriften. Es wird nicht automatisch aktiviert.

Das Archiv liegt unter `Optional Add-ons\Chimera Official`:

`Chimera 1.0.0r1326 - Official Backup.zip`

1. Schließe Halo. Sichere die aktive Restored-`strings.dll` und deine `chimera.ini` in einem separaten Ordner.
2. Entpacke das ZIP an anderer Stelle. Kopiere nur dessen `strings.dll` neben den Client `haloce.exe`; behalte die vorhandenen Schriften.
3. Behalte INI, `fonts`, `My Games`, Netzwerkeinstellungen, DXVK und Dedicated-Server-Dateien. Überschreibe sie nicht mit offiziellen Vorgaben.
4. Starte Halo und prüfe die Version mit `chimera` in der Konsole. Das Restored-Menü Strg+F10 ist nicht mehr verfügbar.

Offizielles Chimera behält seine Standardfunktionen, enthält aber keine Restored-Menüs, Sprachvorgaben/Match, restaurierten Schriftgrafiken, geometrischen Textkorrekturen, Schutzfunktion für eigene Schriften, Maps-Auswahl, Spartan-/Schild-Effekte, Zeitlupe oder erweiterten Multiserver-Downloader. Es liest Standard-Schriftfamilie, Größe, Gewicht, Versatz und Schatten; Restored-Width, Match und Menüwerte werden ignoriert. Das Aussehen kann abweichen; Karten-/UI-Kompatibilität ist nicht garantiert.

**Zurück zu Restored:** Schließe Halo und kopiere die gesicherte Restored-DLL zurück. Stelle auch ihre passende INI wieder her, falls du sie verändert hast. Karten und Profile bleiben bestehen.

## 11 · Karten suchen und Sammlungen laden

Ziehe die rechte untere Ecke nach unten, um mehr Zeilen zu sehen. Scrolle mit dem Mausrad über der Liste, ziehe den Scrollbalken oder nutze Bild auf und Bild ab.

### Einzelne Karten

1. Öffne **Strg+F10 → Maps → Download maps → Single maps**.
2. **Refresh catalog** aktualisiert den Index. Suche mit **Search** nach Titel oder Kartennamen. Markiere verfügbare Einträge und klicke auf **Download selected**.
3. **Download queue** zeigt Quelle, Fortschritt und Prüfstatus. Die Priorität ordnet wartende Aufträge. Wähle eine Zeile und nutze **Pause download**, **Resume download**, **Cancel download** oder **Retry**. P2P nutzt geprüfte Teile weiter. HTTP beginnt nach einer Pause von vorn.

### Kampagnen, Feuergefecht und Mehrspieler

Öffne **Download maps → Collections** und wähle **Campaign**, **Firefight** oder **Multiplayer**. In der Sammlung siehst du die Reihenfolge und welche exakten Versionen installiert sind. **Download missing maps** reiht fehlende, verfügbare Versionen ein. Eine gleichnamige Datei in anderer Version wird als Konflikt angezeigt und bleibt erhalten.

Starte installierte Missionen unter **Play maps** und Mehrspielerkarten über Halos Mehrspielermenü. Die Reihenfolge hilft bei der Missionsauswahl. Der automatische Übergang hängt von den Skripten der Kartenautoren ab.

### Sammlungen aktualisieren

`collections-feed.url` neben `haloce.exe` verweist auf den HTTPS-Katalog des Projekts. Chimera prüft die Signatur bei der Suche nach Updates beim Start und über **Check updates**. Im portablen Standardprofil liegt die letzte gültige Fassung unter `My Games\Halo CE\chimera\map_collections.signed`. Sie steht auch offline zur Verfügung. Beim Update ändert sich die Sammlungsliste. Kartendateien werden erst auf deine Anforderung eingereiht.

## 12 · Installierte Karten und P2P-Freigabe

### Kartenbestand prüfen

Unter **Installed maps** liest **Rescan files** beide Kartenordner erneut ein. **Verify selected file** prüft die gewählte Datei. **Move to recovery** verschiebt geeignete Dateien nach Bestätigung in den Unterordner `.chimera-map-quarantine` ihres ursprünglichen Ordners. Schließe Halo zur Wiederherstellung und verschiebe die Datei zurück, sofern der Name frei ist.

**Verify all** prüft installierte spielbare Karten aus beiden Ordnern im Hintergrund, unabhängig vom Suchfilter. Die Übersicht zeigt Fortschritt, Probleme und übersprungene Dateien. **Stop verification** behält bisherige Ergebnisse.

Mehrspielerkarten landen standardmäßig unter `My Games\Halo CE\chimera\maps`. Mit `download_map_path` unter `[halo]` in `chimera.ini` kannst du ein anderes Ziel festlegen. Kampagnen- und Firefight-Karten aus dem Panel landen im Ordner `maps` des Spiels.

### Freigabe einstellen

Öffne **P2P sharing**. **P2P downloads** steuert neue BitTorrent-Downloads. **Share maps** steuert Uploads. Die mitgelieferte INI aktiviert beide und **Share: all eligible maps** bietet geeignete geprüfte eigene Karten an. Gespeicherte OFF-Werte in der INI haben Vorrang. Beim P2P-Datenaustausch können andere Spieler deine IP-Adresse sehen.

Zur Einzelauswahl wechsle zu **Share: selected this session**. Setze bei jeder geprüften Datei in **Installed maps** die Option **Share this session**. **Upload: menus / campaign** beginnt bei **2 MiB/s**, **Upload: multiplayer** bei **1 MiB/s**. Der Gesamtgrenzwert wechselt automatisch beim Starten und Verlassen von Mehrspielerpartien. Dauerhafte Einstellungen landen sofort in `[map_p2p]` in `chimera.ini`. Die Dateiauswahl gilt für die Sitzung.
