# Correzione del pannello dopo un tentativo di avvio

Candidata Windows PE32 i386, SHA-256
`1e421077b83a4488893ddb78c056674bd4c1a44827b66a25986fd60684c88de6`.

Nel collaudo assistito della precedente candidata il pannello mostrava le tre
collezioni e le quattro missioni di Lumoria nell’ordine previsto. Con Lumoria A
già presente, il dettaglio continuava a mostrare `0/4 Verified`. Le mappe della
copia portatile erano configurate con percorsi relativi. Il gestore risolve ora
questi percorsi rispetto alla directory di lavoro di Halo prima dell’avvio dei
worker. Le verifiche su identità, reparse point, volumi locali e conflitti
continuano ad applicarsi.

Il log del primo avvio di Lumoria riportava `MAP_NAME_BEGIN lumoria_a` e
`MAP_NAME_RETURNED lumoria_a`. In gioco è comparsa la creazione del profilo.
Dopo il ritorno al menu principale, il pannello era ancora bloccato perché
Halo non aveva notificato l’inizio di un cambio mappa. La correzione rilascia
lo stato d’attesa dopo cinque secondi dal ritorno del comando, al primo tick
valido. Se un cambio mappa comincia, il pannello attende il primo tick valido
del nuovo mondo come prima.

## Verifiche automatiche

- 3.412 controlli delle impostazioni e del ciclo di vita, compresi richiesta
  senza transizione, riapertura, nuovo tentativo e transizione effettiva.
- Test del gestore con `maps` e
  `My Games\Halo CE\chimera\maps` relativi e cambio della directory corrente
  dopo l’inizializzazione. Passano il rilevamento della mappa esatta, il
  conflitto omonimo, l’ordine e la selezione delle versioni in coda.
- Build MINGW32 i686, formato PE32 e confronto dell’elenco degli import con
  la candidata precedente.
