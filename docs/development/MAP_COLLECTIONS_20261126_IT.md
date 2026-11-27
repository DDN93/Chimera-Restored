# Collezioni per Halo Custom Edition

La candidata Windows PE32 i386 estende il Map Manager R2, checkpoint
`4c2393ea33fa030efe4be09fcc0ff423f8544be1`.
SHA-256 della DLL collaudata
`0443d1bbaf835e83217413b9fff82103c1c2e42c8b3f343cf91c74e2aa7609fb`.

## Collezioni incluse

| Categoria | Collezione | Ordine |
|---|---|---|
| Campagna | Project Lumoria | A, B, C, D. [Pubblicazione TM Mapping Team](https://halomaps.org/hce/detail.cfm?fid=6507) |
| Firefight | Firefight Descent | Descent. [Pubblicazione degli autori](https://www.moddb.com/mods/firefight-descent/news/map-is-available-for-download) |
| Multigiocatore | BattleCity Maps | Livelli 1, 9, 22. [Scheda CE3](https://haloce3.com/downloads/multiplayer/original-multiplayer/battlecity_maps/) |

Il catalogo firmato di FractumSeraph ha seriale `1793481173` e 5.834 voci.
Le richieste HTTP di 2.048 byte al web seed hanno confermato nome interno,
dimensione dichiarata, tipo di scenario e CRC per tutte le otto mappe.
I digest completi attesi provengono dall’indice firmato. [Specifica
dell’indice](https://github.com/FractumSeraph/OpenCE/blob/294f0b7e965e8f5a8b89f6a182e4f014626bc8cb/docs/map_torrents.md)

## Uso e risoluzione delle versioni

Apri **Ctrl+F10 → Maps → Collezioni** e scegli un gruppo. Puoi filtrare
Campagna, Firefight e Multigiocatore. Il dettaglio mantiene l’ordine
delle mappe e indica versione installata, mappa mancante, trasferimento
in coda, conflitto o fonte esatta indisponibile.

**Scarica mancanti** inoltra alla coda soltanto i file assenti con
nome e BLAKE2b-256 corrispondenti all’indice firmato. Anche il CRC deve
coincidere quando indicato. L’inventario controlla la struttura e il
digest dei file locali in background. Omonimi con contenuto diverso
e duplicati nelle due directory sono mostrati come conflitti. La
destinazione è controllata nuovamente all’installazione. I file
esistenti vengono conservati. **Aggiorna** rileva aggiunte, rimozioni
e modifiche effettuate con strumenti esterni.

La coda conserva l’ordine di inserimento a pari priorità e può avviare
due trasferimenti insieme. Se una collezione supera i posti liberi
nella coda, il messaggio indica quanti file sono stati accodati. I
rimanenti possono essere richiesti dopo il completamento dei primi.
Gli ID HaloMaps dell’indice firmato guidano il resolver HTTP verso
la pagina del pacchetto quando il titolo e il nome della mappa
differiscono. L’estrazione accetta il membro richiesto e verifica
il digest prima dell’installazione.

Il catalogo incorpora soltanto metadati. Lumoria scarica le quattro
missioni, mentre l’archivio degli autori comprende anche `ui.map`
e DLL audio. La collezione gestisce soltanto le mappe di gioco. Il
catalogo locale `custom_content.json` continua a organizzare la
vista Livelli locali. La transizione tra missioni dipende dagli script
della mod.

Per cataloghi personalizzati, il file facoltativo `map_collections.json`
va accanto a `chimera.ini`. Quando presente sostituisce le collezioni
incorporate. Lo schema 1 usa `collections` in ordine, con campi `id`,
`title`, `kind` (`campaign`, `firefight` o `multiplayer`) e `maps`.
Ciascuna mappa indica `name` senza estensione, eventuale `title`,
`blake2b` di 64 cifre esadecimali e l’eventuale `checksum` di
otto cifre esadecimali. Fonti e URL vengono risolti dall’indice
firmato. Il percorso del file rimane locale alla copia del gioco.

## Aggiornare le raccolte dai readme

1. Dalla radice del repository, con Node.js 20 o successivo, recupera l’indice e la firma. Conserva la coppia per riprodurre la ricerca anche offline. Il comando `--index` verifica la firma prima di leggere le voci. Il risultato raggruppa le possibili serie per archivio comune, somiglianza dei nomi e parole chiave.

   ```powershell
   New-Item -ItemType Directory -Force build/map-discovery | Out-Null
   $url = 'https://raw.githubusercontent.com/FractumSeraph/OpenCE/map-index/map_torrents.txt'
   curl.exe -fsS $url -o build/map-discovery/map_torrents.txt
   curl.exe -fsS "$url.sig" -o build/map-discovery/map_torrents.txt.sig
   node scripts/discover-map-collections.mjs --index build/map-discovery/map_torrents.txt --discovery build/map-discovery/candidates.json
   ```

2. Per ogni candidata consulta il readme dell’autore e i nomi dei file presenti nell’archivio. Verifica categoria, missione iniziale, ordine e versione. In `data/map_collections/reviewed.json` registra fonte e motivo dell’ordine nei campi `readme` e `order_evidence`, nome e SHA-256 dei readme in `documents` e i livelli giocabili in sequenza in `maps`. Ogni membro indica il nome interno, la fonte esatta (`halomaps:ID` o `halonet:archivio.zip`) e il BLAKE2b della versione verificata. Se le prove lasciano incerto l’ordine, la serie resta tra i candidati.

3. Genera il catalogo con la stessa coppia indice/firma e controlla le modifiche. Il generatore conserva le raccolte incorporate e quelle già presenti nel file di uscita. Un ID in conflitto o una versione ambigua interrompe l’aggiornamento.

   ```powershell
   node --test tests/discover_map_collections.test.mjs
   node scripts/discover-map-collections.mjs --index build/map-discovery/map_torrents.txt --review data/map_collections/reviewed.json --output config/map_collections.json
   node scripts/build-local-collections.mjs config/map_collections.json config/custom_content.json
   ```

4. Nella copia di test salva i due cataloghi preesistenti, se presenti. Colloca `map_collections.json` e `custom_content.json` accanto a `haloce.exe`. Per un catalogo locale personalizzato conserva anche i gruppi aggiunti dall’utente quando integri l’output generato.
5. In **Ctrl+F10 → Maps → Collections → Refresh** controlla l’ordine dei capitoli e premi **Download missing maps** per accodare le versioni mancanti. In **Maps → Local → Refresh** il secondo catalogo raggruppa le mappe installate sotto **Campaigns** e **Firefight**. Per avviare un livello selezionalo e premi **Load selected → Confirm load**. I passaggi automatici tra missioni dipendono dagli script della campagna.
6. Dopo il collaudo ripristina i cataloghi precedenti. Se prima erano assenti, rimuovi le copie temporanee per tornare alle raccolte incorporate. Le istruzioni dettagliate e gli esiti della prova su Airlock e Truth Island si trovano nel [report del collaudo](../../reports/MAP_COLLECTION_DISCOVERY_20261126_IT.md).

## Collaudo

- **Compilazione** MSYS2 MINGW32 i686, formato PE32 e stesso elenco
  di import DLL della R2.
- **Prova su rete e file reali** nella directory mappe della copia
  `game/test_en_individual`, con Halo chiuso. L’eseguibile di prova
  ha collegato il Map Manager di produzione. Con BattleCity 1
  preinstallata ha messo in coda, nell’ordine, soltanto BattleCity 9
  e 22. Il locator ha fornito copie di identità incompatibile, che sono
  state scartate. Gli ZIP HaloNet indicati dall’indice hanno fornito
  i file esatti. Il digest di tutte e tre le mappe e il timestamp
  della prima sono stati verificati. La seconda richiesta di download
  ha aggiunto zero trasferimenti.
- **Casi automatici sintetici** con la coda reale e fonte controllata.
  Inclusi ordine, omissione della versione esatta già installata,
  conflitto con stesso CRC e dimensione ma byte diversi, fonte
  omonima errata e rifiuto di uno scenario multiplayer in una campagna.
  Passano 158 controlli del parser e 33 regressioni HTTP/TLS e archivi.
- **Interfaccia** 55.709 verifiche automatiche e 11.497 misure GDI
  nelle otto lingue. La DLL finale ha raggiunto il menu principale
  in Halo a 1280 × 720. Il comando remoto Ctrl+F10 è rimasto senza
  effetto. La navigazione interattiva del pannello e l’avvio delle
  missioni Lumoria/Descent restano da verificare in gioco.
- **Ripristino** tutti i 180 file della copia di prova coincidono con
  gli hash iniziali. Gli SFX del 25 novembre sono fuori da questa
  candidata.
