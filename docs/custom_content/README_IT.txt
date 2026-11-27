CHIMERA RESTORED — CONTENUTI PERSONALIZZATI

Apri Ctrl+F10 e scegli la scheda laterale Maps, separata dai cheat.
Campaigns e Firefight mostrano prima i gruppi del catalogo e poi le missioni
nel loro ordine esplicito. Other levels contiene le mappe single player
rilevate che non appartengono a un gruppo conosciuto.
Refresh rilegge le due cartelle mappe configurate e l'eventuale file locale
custom_content.json accanto a chimera.ini. Il catalogo non e' obbligatorio.
Seleziona una missione, premi Load selected e poi Confirm load.
Il caricamento e' bloccato durante una connessione multiplayer. Non viene
attivato alcun cheat; resta la pulizia Focus/Spartan/esplorazione esistente.

Il controllo dei file legge le intestazioni solo entrando nella scheda o
premendo Refresh. Accetta .map anche maiuscolo e le varianti compresse
Chimera CE/retail supportate. Nome interno e nome del file devono coincidere.
Sono ammessi31caratteri ASCII: lettere, numeri, trattino e underscore.
UI, risorse e mappe multiplayer sono escluse. Il file selezionato viene
ricontrollato prima dell'avvio. Un file nella cartella primaria prevale sullo
stesso nome nella cartella download anche quando non e' una mappa single
player valida. Se il motore risolverebbe un altro file, il caricamento viene
rifiutato. Se cambia l'identita' di una sorgente gia' in cache, occorre
riavviare Halo; le cache attive non vengono forzate a scaricarsi.
Questo controllo non garantisce la validita'
completa o la compatibilita' della mappa; loader e controlli CRC restano attivi.

La campagna originale r220 e' riconosciuta tramite riferimenti numerici delle
intestazioni verificate: otto lingue Shared e inglese Individual. Chiamare un
file a10 non basta per farlo diventare la campagna originale. Un catalogo puo'
descrivere una campagna sostitutiva, ma non riclassificare un originale
riconosciuto. Le missioni mancanti rimangono visibili e non caricabili.

Halo CE non ha un tipo universale Firefight nell'intestazione. Le mappe
sconosciute rimangono in Altri livelli: non si indovina la categoria dal nome.
Il catalogo descrive nomi, categorie e ordine. Non esegue comandi arbitrari,
non accetta percorsi e non modifica le mappe.

PASSAGGIO TRA LE MISSIONI
Gli script e i collegamenti gia' previsti dalla mod continuano a gestire la
progressione. Il selettore carica la missione scelta. Il solo catalogo non
aggiunge un rilevatore della fine missione e non forza il livello successivo.
Prev page e Next page cambiano pagina dell'elenco, non la missione in gioco.
Non si usano timer o conteggi delle uccisioni per indovinare quando terminare.

CATALOGO FACOLTATIVO
L'esempio allegato e' solo documentazione. Non copiarlo come catalogo attivo
senza sostituire i nomi inventati con quelli verificati della mod reale.
Lo schema1 contiene groups con id, title, kind e missions; kind puo' essere
campaign o firefight. Ogni missione ha code senza .map e title UTF-8.
IDgruppi e codici missioni devono essere unici; halo-original e' riservato.
Limiti:1MiB,128gruppi,512missioni nel catalogo, profondita'JSON12 e16384eventi.
Un catalogo non valido viene rifiutato per intero. Le mappe valide rilevate
restano disponibili sotto Altri livelli. Non viene installata alcuna mod finta.

PROTEZIONE FONT
Le mappe/UI custom sconosciute mantengono i font nativi per impostazione
predefinita. Nella scheda Maps compare Custom fonts: Protected. Override ON e'
un consenso esplicito per la sola mappa corrente, azzerato al cambio mappa.
Non riscrive INI o preset originali. Anche la scheda Fonts indica lo stato.
I contesti originali verificati conservano il comportamento gia' collaudato.
Il restauro dei titoli bitmap mantiene i propri controlli esatti separati;
la grafica di una nuova UI non viene sovrascritta indiscriminatamente.
L'override esplicito usa i valori manuali dell'INI e non applica i preset
di una lingua originale alla mappa custom. Match ON richiede comunque una
firma font riconosciuta. Per un font sconosciuto scegli Match OFF e Family
manualmente. Il consenso non cambia le calibrazioni originali salvate.

COMPATIBILITA' RISORSE RESTORED
Questo menu non rende compatibile qualsiasi vecchia mod con le risorse Full
Shared e non aggiunge OpenSauce. Va usata una distribuzione compatibile con
i requisiti di ciascuna mod. Non sostituire le risorse della release Shared
per adattarle a un'altra mod. Qui non vengono distribuiti livelli aggiuntivi.
