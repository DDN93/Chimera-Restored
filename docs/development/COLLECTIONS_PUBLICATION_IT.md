# Pubblicare un aggiornamento delle raccolte

Chi mantiene Chimera verifica l’appartenenza e l’ordine delle missioni, firma la versione e pubblica **un file** su un hosting HTTPS. Un client che ha già ricevuto la DLL con l’aggiornamento automatico e l’indirizzo del feed può ricevere le versioni successive senza scaricare lo SFX. La prima installazione di questa funzione richiede la nuova DLL.

## Prima pubblicazione

La chiave pubblica Ed25519 di questo progetto è `4f5756c119ee45a93fe7ce618652b278a0f7ea22bfd52d0ccb01de9ffde087d7`. Il feed iniziale, seriale `1`, contiene 20 raccolte e 41 mappe. Il suo SHA-256 è `e0a2a3c5b10c1bdfd79b6eb69939d394193cd6cfa89229198426a84cd4cb75a0`.

Il 27 novembre 2026 il catalogo è stato pubblicato sul ramo `main` di `DDN93/chimera-map-collections`. La lettura anonima ha restituito HTTP 200 e il verificatore Windows x86 ha accettato il file firmato. Le successive revisioni si pubblicano sullo stesso percorso. [Prima pubblicazione](https://github.com/DDN93/chimera-map-collections/commit/44f9451a1af0dc83ed977d2278f5f5d1ed5511fd) · [URL diretto per Chimera](https://raw.githubusercontent.com/DDN93/chimera-map-collections/main/collections-v1.signed)

Su questo PC la chiave di firma è già stata generata in `%LOCALAPPDATA%\Chimera-Restored\publisher\collections-ed25519.pem`. L’ACL della cartella e del file riserva l’accesso all’account Windows del manutentore. Conservare una copia privata protetta separatamente dal repository e dalla release. Per verificare quale chiave è presente è sufficiente visualizzare la parte pubblica.

```powershell
$publisherKey = Join-Path $env:LOCALAPPDATA 'Chimera-Restored/publisher/collections-ed25519.pem'
node scripts/publish-collections.mjs public --key $publisherKey
```

Lo script `scripts/New-CollectionsPublisherKey.ps1` crea una nuova identità di firma in un'installazione di pubblicazione inizialmente vuota. Per migrare il manutentore su un altro PC occorre ripristinare la chiave privata esistente. Una chiave diversa richiede la distribuzione di un client che ne riconosca la parte pubblica.

## Preparare la versione successiva

1. Rigenerare `config/map_collections.json` dai dati verificati seguendo la [procedura di ricerca e revisione](MAP_COLLECTIONS_20261126_IT.md). Scegliere un seriale intero superiore all’ultimo pubblicato. Un esempio per la versione successiva alla prima è `2`.
2. Dalla radice del repository, indicare col parametro `--previous` una copia esatta del feed pubblico precedente. Il comando verifica la firma precedente e la corrispondenza del catalogo locale. L’opzione è necessaria per confrontarsi con l’ultima pubblicazione quando si prepara l’output in una nuova cartella. Se il file di uscita esiste già, il confronto con quel file avviene automaticamente.

```powershell
node scripts/build-local-collections.mjs config/map_collections.json config/custom_content.json
$publishDir = 'build/collections-publish'
New-Item -ItemType Directory -Force $publishDir | Out-Null
$nextFeed = Join-Path $publishDir 'collections-v1.signed'
$previousFeed = 'build/previous-release/collections-v1.signed'
node scripts/publish-collections.mjs sign --serial 2 --key $publisherKey --catalog config/map_collections.json --local config/custom_content.json --previous $previousFeed --out $nextFeed
node scripts/publish-collections.mjs verify --feed $nextFeed --public-key 4f5756c119ee45a93fe7ce618652b278a0f7ea22bfd52d0ccb01de9ffde087d7
```

3. Caricare `collections-v1.signed` come file statico binario sotto un indirizzo HTTPS stabile del progetto. Configurare il server per restituire i byte del file a una GET anonima, con certificato attendibile e senza redirect. L’indirizzo deve essere quello del contenuto. Per esempio, la pagina HTML di un repository mostra un’interfaccia e non restituisce il feed. Usare una pubblicazione atomica lato host ed evitare cache CDN di lunga durata su questo nome stabile. Il percorso di uscita usato dal comando è locale; il comando di firma non effettua un upload.
4. Scaricare il feed dall’URL diretto pubblico e ripetere `verify` sulla copia scaricata. Per distribuire il client, copiare `config/collections-feed.url` accanto a `haloce.exe` insieme alla DLL. Chi usa già la DLL con il catalogo firmato può aggiungere il solo file URL. L’impostazione `url` nella sezione `[map_collections]` di `chimera.ini` ha precedenza sul file.

Quando si deve correggere una pubblicazione, firmare il contenuto corretto con un seriale maggiore. Il client conserva l’ultima versione valida anche se la firma successiva fallisce. Le nuove raccolte aggiornano la scheda **Collections** e l’organizzazione della libreria **Local**. Il download delle mappe resta un’azione separata del giocatore.

## Formato verificabile

Il file inizia con la riga ASCII `chimera-restored-collections 1`, seguita da una riga di 128 cifre esadecimali minuscole per la firma, dalla riga del seriale decimale e dai byte UTF-8 esatti di `map_collections.json`. Le tre righe di intestazione terminano con LF. La firma copre l’intestazione di tipo seguita da LF, il seriale seguito da LF e l’intero JSON. Il seriale è compreso fra 1 e 9007199254740991. Cambiare gli spazi, la terminazione di riga o un byte del JSON dopo la firma invalida la pubblicazione.

Il client ricava **Local** dalla stessa lista firmata. Il produttore confronta la proiezione con `custom_content.json` prima della firma. Le versioni delle singole mappe si risolvono attraverso l’indice firmato di FractumSeraph, che conserva una propria chiave distinta. Nel feed delle raccolte viaggiano esclusivamente metadati.
