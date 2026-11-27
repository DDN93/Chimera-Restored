# Map Manager, seconda candidata del 26 novembre 2026

La candidata Windows PE32 i386 è stata compilata da una modifica del
checkpoint `73990f4baacbe35d5c2b404a7323cafbb5cb14c4`.
SHA-256 di `strings.dll`
`0c6bf4331350830d733d8f2060cc97d4eebef1a53f6e6890db873170c65fe13b`.

## Funzioni

- **Maps → Installed** mostra le mappe in entrambe le directory configurate.
  Offre ricerca, spazio occupato, CRC presente nell’intestazione, stato della
  verifica e segnalazione delle omonimie. La verifica completa viene eseguita
  su richiesta in un worker. Il CRC mostrato proviene dall’intestazione
  della mappa. La corrispondenza con il catalogo richiede anche dimensione
  e hash BLAKE2b corretti.
- **Remove** consente di selezionare fino a 16 mappe e chiede una seconda
  conferma legata alla selezione e alla revisione dell’inventario. I file
  selezionati vengono spostati uno alla volta in `.chimera-map-quarantine`,
  nella loro directory `maps`, con controllo d’identità prima dello
  spostamento. Le mappe originali, attive o in cache, le risorse e i profili
  sono protetti. Una mappa omonima in più directory richiede disambiguazione
  fuori dal pannello. Per recuperare una mappa, a gioco chiuso la si riporta
  dalla quarantena alla directory originale se il nome è libero.
- **Maps → Settings** salva il consenso globale in `[map_p2p] sharing_enabled`,
  inizialmente disattivato. Per condividere una mappa si abilita anche
  BitTorrent, si verifica la mappa in **Installed** e si seleziona il
  consenso per quel file. La selezione per file vale per la sessione.
  Una mappa ottenuta via HTTP è idonea se coincide con il contenuto nativo
  CE firmato e verificato dal motore torrent. L’upload si ferma uscendo
  dal menu, disattivando la condivisione o revocando il consenso. Il limite
  corrente è di quattro mappe a 64 KiB/s complessivi.
- **Maps → Downloads** esegue fino a due trasferimenti richiesti dal pannello.
  Una priorità superiore anticipa le richieste in attesa. Pausa, ripresa,
  annullamento e riprova riguardano il trasferimento selezionato. BitTorrent
  conserva i pezzi parziali e li ricontrolla alla ripresa. Dopo una pausa
  esplicita, il trasferimento HTTP ricomincia. La vista mostra velocità,
  percentuale, stima quando disponibile, peer, seed e fonte.

## Test

| Prova | Risultato osservato |
|---|---|
| Compilazione MSYS2 MINGW32 | PE32 i386, 13 import DLL già presenti nella linea di sviluppo. |
| Join reale Halo CE / SAPP 10.2.1 CE | Client avviato da `game/test_en_individual` con `battlecity_lvl1.map` assente e fallback HTTP di Chimera disattivato. L’installazione ha registrato `INSTALL_OK`, il server isolato su `127.0.0.1:23842` ha registrato un giocatore nella mappa e Computer Use ha mostrato la partita. |
| Identità della mappa al join | 9.384.192 byte, SHA-256 `8aa178ef98818a80a969aebcdd4226a21fdef6d76fd02ca6f1495f1635a8ae68`. La prova ha usato il percorso BitTorrent. L’origine esatta dei singoli pezzi non è registrata dal log di installazione. |
| FractumSeraph → Chimera e Chimera → FractumSeraph | Motore e `torrent_check` originali dal commit `294f0b7e965e8f5a8b89f6a182e4f014626bc8cb`, compilati come processo separato con adattatore di test locale. In entrambe le direzioni 600.000 byte sintetici su loopback, SHA-256 `7663f242b2cca6e62ce30d705180c3b15193851402be8154569c16118b6ba1d8`. Dopo lo stop del seed, il listener risultava chiuso e un nuovo tentativo riceveva zero byte. |
| Seeding volontario, prove automatiche reali su socket | Otto casi di rifiuto, due download simultanei con condivisione cessata durante i trasferimenti, file aperto in sola lettura e bloccato contro modifiche. Un download privo di consenso individuale ha servito zero byte anche con condivisione globale abilitata. |
| Coda e Installed | Test del gestore reale con fonte di prova controllata: priorità, pausa in coda e durante il trasferimento, ripresa, annullamento, riprova, telemetria, due spostamenti in quarantena e rifiuto di revisioni obsolete. 75 controlli dell’inventario nativo. Il caso opzionale di symlink ha restituito Windows 1314. Le junction sono state provate. |
| Regressioni | 209 verifiche del catalogo, 48 del payload, 44 dei formati di archivio, quattro della riservatezza dei log, prove di lifecycle, 33 HTTP/TLS locali con archivi e suite HTML. |
| Pannello | 55.566 controlli automatici e 9.321 misure GDI, otto lingue e quattro altezze. Computer Use ha acquisito il menu principale anche in finestra a 1280 × 720, ma l’input sintetico non ha aperto Ctrl+F10. Il collaudo diretto di Installed, Downloads e Settings rimane da completare. |

## Stato dei pacchetti e ripristino

I nove SFX della release 2026.11.25 corrispondono ancora ai rispettivi
SHA-256 del manifest. La verifica interattiva del Map Manager è la prova
mancante per aggiornare i pacchetti. Lo scambio Fractum è stato collaudato
con il suo eseguibile di trasporto in loopback. Il gioco OpenCE completo
e il seeding verso un giocatore su un’altra rete restano fuori dalla prova.
La nota `source/chimera/src/map_downloader/p2p/transport/NOTICE.md` descrive
gli adempimenti per la redistribuzione del trasporto importato.

Il rollback ha verificato tutti i 180 file della copia client, inclusi
DLL, INI e file in `My Games`. Il server isolato è stato spento e i file
verificati coincidono con gli hash iniziali. Tutte le prove si sono svolte
nelle copie di test. Non è stato installato software né modificato il
firewall.

La coda e i consensi individuali sono in memoria. I pezzi torrent possono
sopravvivere al riavvio del gioco. Le impostazioni avanzate di velocità
e concorrenza rimangono fisse, e le mappe CE compresse possono essere
verificate localmente ma non sono ammesse al seeding in questa candidata.
