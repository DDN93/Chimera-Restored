# G5 — Chimera Restored: pannelli e comandi

Halo Custom Edition Restored · Edizione portatile r220 · Build del 27 novembre 2026

Apri il pannello nel gioco, regola caratteri e visuale, usa gli strumenti per la campagna e scopri dove Chimera salva le impostazioni. Il G1 resta il riferimento generale di Chimera e il G2 approfondisce console e DevMode.

## 01 · Trovare il pannello e verificare la build

### Aprire i controlli in gioco

**Prima di iniziare**

- Seleziona un profilo giocatore e carica la scena in cui vuoi controllare l'effetto.
- Chiudi la console prima di aprire il pannello.

1. Premi **Ctrl+F10** nella finestra di Halo.
2. Scegli **Fonts**, **Visuale**, **Cheats** o **Maps**.
3. Passa il puntatore sopra un controllo per leggerne l'aiuto.
4. Premi **Esc** o **Ctrl+F10** per chiudere il pannello.

> **Risultato:** I controlli del giocatore riprendono quando chiudi il pannello.

**Ripristino:** Per annullare una modifica ai caratteri o alla visuale, usa il pulsante di annullamento della scheda prima di salvare. I valori Spartan Custom sono salvati automaticamente.

### Verificare quale DLL è in uso

Con `console=1` nella sezione `[halo]`, apri la console con il tasto previsto dalla tua tastiera e digita il comando seguente.

```text
chimera
```

Il comando mostra la versione riconosciuta da Chimera. Il numero di versione può essere condiviso da più build. Per identificare esattamente il file `strings.dll`, confronta il suo SHA-256 con quello del pacchetto Chimera.

Tutti e sette gli slider restano visibili con **Compact -** e **Expand +**. Clicca sul valore per digitarlo. Trascina l'angolo inferiore destro per ridimensionare il pannello.

## 02 · Caratteri e preset per lingua

Se l'INI non è ancora inizializzato, al primo avvio con una lingua e un formato supportati Chimera applica il preset corrispondente e lo salva come base manuale. Agli avvii successivi mantiene le regolazioni salvate.

L’inizializzazione automatica vale solo per mappe e UI originali riconosciute. Con una mappa o UI personalizzata sconosciuta, i font nativi restano protetti e l’INI non viene inizializzato automaticamente. Prima di attivare la sostituzione, consulta il capitolo 09.

### Adattare una categoria

1. Apri **Ctrl+F10 → Fonts** e scegli la categoria con **<** o **>**.
2. Scegli **Manual** per modificare l'anteprima. Usa **Reload fonts from INI** per partire dai valori salvati.
3. Attiva **Highlight** per evidenziare in anteprima i testi visibili della categoria.
4. Modifica un valore per volta. Controlla la riga **Loaded** per vedere il carattere effettivamente in uso.
5. Se l'anteprima va bene, premi **Save all fonts** in basso.

| Controllo | Effetto |
| --- | --- |
| **All text preview** | Alterna tutti i testi nativi o sostituiti conservando i valori delle categorie. |
| **Replace this category** | Alterna testo nativo o sostituito per la sola categoria in modifica. |
| **Font family / Auto-match font family** | Scegli un font da cercare e provare oppure lascia a Chimera la scelta della famiglia sostitutiva in base al font nativo. |
| **Size, Character width, Font weight** | Regolano dimensione, larghezza e peso delle sostituzioni. **Character width 0** indica larghezza automatica per i font sostitutivi. |
| **Horizontal/Vertical offset, Shadow horizontal/vertical** | Spostano rispettivamente il testo e l'ombra. |
| **Reload this category** | Ripristina la categoria selezionata ai valori salvati. |
| **Apply & save preset** | Applica il preset della lingua caricata a tutte e sei le categorie e lo salva nell'INI. |

> **Risultato:** L'anteprima cambia subito. Il salvataggio conserva i valori nel file `chimera.ini`.

**Ripristino:** Nella stessa riga, **Undo & close** annulla e chiude. **Reload fonts from INI** rilegge l'INI in modalità manuale. Prima di **Apply & save preset**, fai una copia dell'INI. Il preset sostituisce tutte e sei le categorie.

## 03 · Campo visivo, FPS e HUD

### Regolare la visuale

1. Apri **Ctrl+F10 → Visuale → HUD**.
2. Scegli **FOV automatico** per adattare il campo visivo al formato dello schermo, **FOV del gioco** per lasciare il controllo a Halo oppure un valore manuale tra **30 e 150 gradi**.
3. Scegli la disposizione widescreen dell'HUD. **Disattivato** non è disponibile quando il sistema dei font HUD è attivo. **Blocca FOV arma** mantiene stabile il campo visivo del modello dell'arma quando cambia la visuale.
4. Apri **Frequenza fotogrammi (FPS)** per **Mostra FPS** e per impostare il **Limite FPS** tra **30 e 1000**. Il driver e VSync possono applicare altri limiti.
5. Premi **Salva in INI** nella riga in basso di una delle due schede di Visuale.

### Posizionare l'HUD

Apri **Visuale → HUD**. **Restored** usa margini orizzontale e verticale **32/24**, **OG Xbox** usa **48/36** e **PC** usa **8/8**. Usa **Manuale** per regolare i margini nelle unità dell'HUD. Le guide dei margini e la visibilità dell'HUD valgono per la sessione. Il pacchetto appena estratto parte in **Restored**.

> **Risultato:** Al prossimo avvio Chimera rilegge `[visual]` e `[hud_layout]` salvati. Risoluzione e frequenza restano in `[video_mode]`.

**Ripristino:** **Annulla modifiche** ripristina gli ultimi valori caricati o salvati. **Ricarica INI** scarta l'anteprima e rilegge il file. Entrambi i pulsanti si trovano nella riga in basso delle due schede di Visuale.

## 04 · Campagna, Spartan e scudi

### Scegliere gli effetti Spartan

1. Durante la partita, apri **Ctrl+F10 → Cheats → Spartan**.
2. Scegli **Original**, **Books preset** o **Custom**. Books imposta valori predefiniti e una tua modifica passa a Custom.
3. Regola il danno melee e la spinta separatamente. Apri **Overshield boosts >** per configurare effetti temporanei quando il sovrascudo è attivo.
4. Chiudi il pannello per riprendere il controllo.

| Controllo | Effetto |
| --- | --- |
| **Gentle push** | Aggiunge un piccolo contraccolpo sul melee. |
| **Launch on kill / Launch every hit** | Lancia rispettivamente sul colpo letale o anche su un colpo non letale. |
| **Melee instant kill** | Aumenta fortemente il danno melee verso i bersagli idonei. Rispetta immunità e regole del motore. |
| **Melee energy shields** | Consente al giocatore a piedi di abbassare con colpi melee le barriere Covenant piazzate a terra. |

### Usare Melee energy shields

**Books preset** abilita l'opzione. In **Custom** puoi attivarla o spegnerla esplicitamente. Il colpo applica alla barriera compatibile il **70%** del danno melee dell'arma, poi il moltiplicatore Spartan. Nel collaudo di `b30`, con il fucile al plasma equipaggiato e lo scudo carico, sono serviti **3 colpi a 1×**, **2 in Books** e **1 a 3×**. Lo scudo si ricarica. Il numero di colpi dipende dall'arma e dalle condizioni.

> **Risultato:** General e Spartan sono disponibili in campagna e in una partita LAN non pubblica che ospiti da solo. Custom salva i valori in `[spartan_custom]`. Il gioco parte in **Original**.

**Ripristino:** Seleziona **Original** per ripristinare gli effetti Spartan. **General → Disable cheats** azzera le spunte dei trucchi. Ripristina telecamera, wireframe e velocità del gioco dai rispettivi controlli. Gli oggetti già creati restano sulla mappa.

### Esplorare una mappa

**Maps → Play maps** consente di scegliere e caricare una mappa campagna installata. Seleziona prima un profilo e salva il progresso. **Cheats → Camera** apre i comandi della telecamera libera e del wireframe. Telecamera e wireframe sono disponibili anche nelle partite locali ospitate con il solo host. Il teletrasporto alla telecamera resta una funzione della campagna.

**Cheats → General → Game speed** regola la velocità globale, compresa quella del personaggio. Clicca sul valore centrale per tornare a **1×**.

## 05 · Rallentatore

Il rallentatore riduce temporaneamente la velocità dell’intero gioco, compresi i movimenti del giocatore. Funziona in campagna e in una partita LAN non pubblica che ospiti da solo.

Se entra un altro giocatore o la partita LAN diventa pubblica, Chimera annulla le generazioni in coda e ripristina gli effetti temporanei che ha applicato. Gli oggetti già creati e i danni restano fino al ripristino della mappa.

### Abilitare il rallentatore e assegnare un tasto

1. Apri **Ctrl+F10 → Cheats → Slow motion**. Clicca su **Rallentatore: NO** per attivarlo.
2. Clicca su **Assegna tasto**, quindi premi un tasto libero. Per assegnare **Ctrl** o **Shift**, premilo e rilascialo da solo. **Esc** annulla l’assegnazione. **Cancella tasto** rimuove il tasto corrente.
3. Imposta i valori con **−** e **+**. Le modifiche vengono salvate subito in `[focus]` di `chimera.ini`.

| Controllo | Intervallo e valore iniziale |
| --- | --- |
| **Durata** | Da **2,5 a 10 s** reali a carica piena, a passi di **0,5 s**. Valore iniziale **2,5 s**. |
| **Velocità** | Da **0,10× a 0,95×**, a passi di **0,05×**. Valore iniziale **0,75×**. |

Il fattore si applica alla velocità globale corrente. A **1×**, scegliere **0,50×** dimezza la velocità. Il limite effettivo è **0,10×** e la velocità di partenza deve superarlo per attivare il rallentatore.

### Attivare, fermare e ricaricare

Chiudi il pannello e premi il tasto assegnato durante la partita. Con l’HUD visibile, l’orologio e la barra blu compaiono sotto l’indicatore dello scudo nelle missioni originali. Con altri HUD compaiono in basso al centro. Premi lo stesso tasto per fermare il rallentatore e conservare la parte inutilizzata. La velocità precedente torna all’interruzione, all’esaurimento o quando apri il pannello o metti in pausa. A rallentatore inattivo, una carica vuota torna piena in **20 s** di gioco effettivo. Cambiare la durata conserva la percentuale di carica.

Con **Segnali: SÌ** senti un suono all’avvio e all’uscita dal rallentatore durante la partita.

**Ripristino:** Fai clic su **Rallentatore: SÌ** per spegnerlo e conservare tasto e valori.

**Segnali** regola i suoni del rallentatore. **Sfumatura** aggiunge un bordo blu. **Suoni mondo: Attenua** è un'opzione sperimentale che riduce alcuni suoni di gioco durante il rallentatore.

## 06 · Console e download delle mappe

### Consultare DevMode

Il pannello Fonts e Visuale funziona con DevMode spento. Controlla lo stato da console prima di cambiarlo. Il pacchetto portatile include una preferenza iniziale per DevMode.

```text
chimera_devmode
chimera_devmode 0
```

> **Risultato:** La prima riga legge lo stato e la seconda lo disabilita. Il comando salva lo stato in `preferences.txt`.

**Ripristino:** Se ti servono di nuovo i comandi di sviluppo, usa `chimera_devmode 1`.

### Scaricare una mappa mancante

Entra nel server come al solito. Per una mappa mancante, Chimera mostra l'avanzamento nel gioco. Se la fonte standard non riesce a fornire il file, Chimera prova le fonti alternative configurate e valida il file prima di installarlo. Se nessuna fonte offre una copia utilizzabile, il tentativo termina con un errore.

Nella configurazione portatile standard trovi le mappe in `My Games\Halo CE\chimera\maps`. La chiave `[halo] download_map_path` può cambiare questa destinazione. Il registro `map_fallback.log` si trova nella cartella dati Chimera. Per disabilitare le sole fonti alternative, a gioco chiuso usa `enabled=0` nel file opzionale `map_fallback.ini` accanto al registro.

Le impostazioni alternative e l’indice mappe HaloNet sono incorporati nella DLL. I file esterni di configurazione e indice sono override opzionali, non requisiti d’installazione. I payload MAP, ZIP, RAR/RAR5 e 7z vengono controllati prima dell’installazione; mappe assenti o non valide vengono rifiutate.

Per le mappe nell'indice firmato, Chimera può usare BitTorrent per scaricare la versione esatta quando entri in un server. I capitoli 11 e 12 spiegano download manuali e P2P.

## 07 · Salvataggi, aggiornamento e ripristino

| File o cartella | Cosa contiene |
| --- | --- |
| `strings.dll` accanto a `haloce.exe` | Build Chimera del client. |
| `chimera.ini` | Configurazione, caratteri, visuale e valori personalizzati Spartan. |
| `fonts` | Caratteri usati dalla build portatile. |
| `My Games\Halo CE` | Profili e salvataggi nel percorso standard di questo pacchetto. |
| `My Games\Halo CE\chimera\preferences.txt` | Preferenze dei comandi del client. |

### Aggiornare o tornare alla build precedente

1. Chiudi Halo. Conserva DLL, INI, font e profili prima di sostituire file.
2. Confronta la nuova DLL con il checksum del pacchetto Chimera.
3. Copia la DLL solo accanto all'eseguibile client della tua edizione. Conserva l'INI personalizzato e la cartella dei profili.
4. Avvia il gioco, apri il pannello e prova prima una singola modifica.

**Ripristino:** Chiudi il gioco e rimetti i file corrispondenti dal backup, inclusi INI o font se li hai cambiati. Mantieni separati i file del Dedicated Server.

## 08 · Note tecniche

Questa guida descrive la build del 27 novembre 2026 di Chimera Restored per l'edizione portatile r220. I nomi inglesi dei controlli aiutano a riconoscerli quando il pannello li mostra in inglese. Il README dell'edizione e la documentazione della DLL contengono i dettagli di versione e collaudo. Per i comandi generali di Chimera, la console nativa e il server dedicato, consulta i volumi G1–G4.

Le scritte grafiche riconosciute dei menu e dei titoli originali sono restaurate a runtime, compreso l’alone, senza modificare mappe o aree cliccabili. Il restauro è separato dalle tue regolazioni Fonts. Le immagini di una UI custom non vengono sostituite indiscriminatamente. Le intestazioni client F1/F2 seguono la lingua caricata e F2 adatta le colonne; i messaggi forniti dal server non vengono tradotti.

## 09 · Mappe custom, UI e protezione dei font

### Cercare e caricare contenuti single player installati

Apri **Ctrl+F10 → Maps → Play maps**. Scegli **Campaigns**, **Firefight** o **Other levels**, premi **Refresh**, seleziona gruppo e missione, poi **Load selected** e conferma. Seleziona prima un profilo; il caricamento può perdere i progressi non salvati. Non attiva automaticamente i cheat.

Il browser cerca mappe single player valide nella cartella principale e in quella configurata per i download. Esclude mappe multiplayer, UI e risorse. Le mappe single player non classificate compaiono in **Other levels**. Il file locale opzionale `custom_content.json`, accanto a `chimera.ini`, può definire gruppi campagna o Firefight e un ordine esplicito delle missioni. Le missioni mancanti non sono caricabili. Il nome non basta per riconoscere Firefight e il browser non scarica campagne.

Il passaggio di missione resta affidato agli script dell’autore. Non esiste una fine automatica universale né una missione successiva indovinata. Usa il selettore se la mod richiede caricamenti manuali. Servono risorse compatibili con l’edizione Shared o English Individual; Chimera non elimina i requisiti OpenSauce/YELO e SPV3.

### Font custom e Universal UI opzionale

I contenuti sconosciuti mantengono i font nativi. Per consentire la sostituzione solo nella mappa corrente usa **Maps → Play maps → Font custom: Protetti**. Vengono usati i valori manuali INI; il cambio mappa azzera il consenso. **Auto-match font family** richiede comunque un font riconosciuto. Per un font sconosciuto disattiva Match e scegli Family manualmente. I preset salvati restano conservati.

Solo English Individual include **Universal UI 1.1** inattiva in `Optional Add-ons`. Il PDF inglese spiega backup e installazione manuale di `maps/ui.map`. La UI originale resta attiva per default. Pulsanti e diciture “Coming Soon” restano quelli del 2014: aggiornare i link non li riscrive. Usa **Maps → Play maps** per mappe compatibili successive. L’add-on non include missioni custom.

## 10 · Backup opzionale di Chimera ufficiale

Chimera Restored resta attivo per default. È inclusa la **DLL ufficiale Chimera 1.0.0r1326 non modificata** (1 novembre 2026), per confronto o ripristino alternativo, con licenza e README originali. Lo ZIP contiene soltanto questi tre file, senza INI predefinito o font. Non si attiva automaticamente.

Trovi l’archivio in `Optional Add-ons\Chimera Official`:

`Chimera 1.0.0r1326 - Official Backup.zip`

1. Chiudi Halo. Salva la `strings.dll` Restored attiva e il tuo `chimera.ini` in una cartella di backup separata.
2. Estrai lo ZIP altrove. Copia solo la sua `strings.dll` accanto al client `haloce.exe`; conserva i font esistenti.
3. Conserva INI, `fonts`, `My Games`, impostazioni di rete, DXVK e file Dedicated Server. Non sovrascriverli con i valori ufficiali predefiniti.
4. Avvia Halo e verifica la versione con `chimera` nella console. Il pannello Restored Ctrl+F10 non sarà disponibile.

Chimera ufficiale conserva le sue funzioni standard, ma non pannelli Restored, preset/Match, restauro delle scritte grafiche, correzioni geometriche, protezione font custom, browser Maps, effetti Spartan/scudi, rallentatore o downloader multiserver potenziato. Legge famiglia, dimensione, peso, offset e ombre standard; ignora Width, Match e impostazioni del pannello Restored. L’aspetto può cambiare e la compatibilità con mappe/UI non è garantita.

**Tornare a Restored:** Chiudi Halo e ripristina la DLL Restored salvata. Ripristina anche il suo INI corrispondente se lo hai modificato. Non occorre sostituire mappe o profili.

## 11 · Cercare mappe e scaricare raccolte

Trascina verso il basso l’angolo inferiore destro per mostrare più voci. Usa la rotella sopra l’elenco, trascina la barra di scorrimento oppure premi Pag Su e Pag Giù.

### Mappe singole

1. Apri **Ctrl+F10 → Maps → Download maps → Single maps**.
2. Usa **Refresh catalog** per aggiornare l'indice. Cerca per titolo o nome della mappa con **Search**, poi seleziona le voci disponibili e usa **Download selected**.
3. Apri **Download queue** per vedere fonte, avanzamento e stato di verifica. La priorità sposta le richieste in attesa. Usa **Pause download**, **Resume download**, **Cancel download** o **Retry** sulla riga selezionata. Il P2P riprende dai pezzi verificati. L'HTTP ricomincia dopo una pausa.

### Campagne, Firefight e multiplayer

Apri **Download maps → Collections** e scegli **Campaign**, **Firefight** o **Multiplayer**. Apri una raccolta per vedere le mappe in ordine e quali versioni esatte sono già presenti. **Download missing maps** accoda quelle mancanti e disponibili. Un file omonimo di versione diversa viene segnalato come conflitto e rimane al suo posto.

Per avviare una missione installata usa **Play maps**. Per giocare su una mappa multiplayer usa il menu Multiplayer di Halo. L'ordine della raccolta aiuta a scegliere le missioni. Il passaggio automatico alla successiva dipende dagli script dell'autore.

### Aggiornare le raccolte

`collections-feed.url`, accanto a `haloce.exe`, indica il catalogo HTTPS del progetto. Chimera verifica la firma quando controlla gli aggiornamenti all'avvio o con **Check updates**. Conserva l'ultima copia valida in `My Games\Halo CE\chimera\map_collections.signed` nel percorso portatile standard. Senza connessione puoi usare l'ultima copia verificata. L'aggiornamento riguarda l'elenco delle raccolte. I file delle mappe entrano in coda quando li richiedi.

## 12 · Mappe installate e condivisione P2P

### Controlla la libreria

In **Installed maps**, **Rescan files** rilegge le due cartelle delle mappe. **Verify selected file** controlla il file selezionato. **Move to recovery** sposta i file idonei nella sottocartella `.chimera-map-quarantine` della cartella da cui provengono, dopo una conferma. Per recuperare un file, chiudi Halo e rimettilo nella cartella originale se il nome è libero.

**Verify all** controlla in background le mappe giocabili installate in entrambe le cartelle, anche quelle fuori dalla ricerca. Il riepilogo indica avanzamento, problemi e file saltati. **Stop verification** conserva i risultati già ottenuti.

Le mappe multiplayer scaricate finiscono in `My Games\Halo CE\chimera\maps` nella configurazione portatile standard. Per cambiarne la destinazione usa `download_map_path` nella sezione `[halo]` di `chimera.ini`. Le mappe di campagna e Firefight scaricate dal pannello vanno in `maps`, nella cartella del gioco.

### Scegli come condividere

Apri **P2P sharing**. **P2P downloads** controlla i nuovi download BitTorrent. **Share maps** controlla l'upload. L'INI del pacchetto li attiva entrambi e **Share: all eligible maps** offre le mappe personalizzate idonee e verificate. Gli OFF già salvati nell'INI vengono rispettati. Gli altri giocatori con cui scambi dati via P2P vedono il tuo indirizzo IP.

Per scegliere i file, passa a **Share: selected this session** e usa **Share this session** in **Installed maps** su ciascun file verificato. **Upload: menus / campaign** parte da **2 MiB/s** e **Upload: multiplayer** da **1 MiB/s**. Sono limiti complessivi che si alternano automaticamente quando entri ed esci dal multiplayer. Le impostazioni persistenti si salvano subito in `[map_p2p]` di `chimera.ini`. La scelta di singole mappe vale per la sessione.
