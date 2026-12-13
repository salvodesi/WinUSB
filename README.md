# WinUSB per macOS

Crea una chiavetta di installazione Windows per computer UEFI x64 o ARM64. Scegli l’ISO corrispondente al **computer di destinazione**. Il Mac serve a preparare la chiavetta. L’app non installa Windows sul Mac e non prepara l’avvio BIOS legacy.

## Build automatica per macOS

Scarica **WinUSB-macOS-universal.zip** e il relativo file **.sha256** dall’[ultima release](https://github.com/salvodesi/WinUSB/releases/latest). Nella cartella di download puoi controllare l’archivio con `shasum -a 256 -c WinUSB-macOS-universal.zip.sha256`. Estrai lo ZIP per ottenere WinUSB.app.

[GitHub Actions](https://github.com/salvodesi/WinUSB/actions/workflows/macos.yml) si avvia alla pubblicazione di ogni nuovo tag. Per una nuova versione aggiorna `CFBundleShortVersionString` in `Info.plist`, incrementa `CFBundleVersion` e pubblica il commit. Crea un tag che corrisponda alla versione, con prefisso `v` facoltativo. Per esempio, per la versione 1.3.2 usa `git tag -a v1.3.2 -m "WinUSB 1.3.2"` e `git push origin v1.3.2`.

Il workflow verifica la corrispondenza tra tag e versione, compila in modalità release, verifica entrambe le architetture, incorpora Qt, applica una firma ad hoc ed esegue i test prima e dopo l’archiviazione. Se i test passano, crea la release GitHub con lo ZIP e il checksum. Non accede alle unità USB. Per riprodurla su un Mac con Qt universale usa `QT_BIN="$HOME/Qt/6.8.3/macos/bin" ./scripts/build-macos.sh`. I file vengono generati in `dist/`.

## Uso

1. Salva un’ISO di Windows sul disco interno. Se l’hai aperta nel Finder, espelli il volume dell’ISO prima di procedere.
2. Collega una chiavetta USB vuota. Si consigliano almeno 16 GB. L’app elenca solo unità che macOS identifica come USB fisiche, esterne, rimovibili e scrivibili.
3. Apri WinUSB.app, scegli il file e usa **Opzioni avanzate…** se vuoi personalizzare Windows. Seleziona le preferenze e premi **Applica**. **Annulla** scarta le modifiche, mentre **Ripristina** deseleziona tutte le caselle. Le scelte restano attive fino alla chiusura dell’app. Premi **Verifica ISO**. Al termine compare una finestra di esito. Dopo averla chiusa, il riepilogo resta nella finestra principale. Questa verifica controlla la struttura, la presenza del caricatore UEFI e, se serve, la disponibilità di wimlib. Non certifica la provenienza dell’ISO.
4. Seleziona l’unità e premi **Crea chiavetta…**. L’app prepara gli eventuali file SWM in una cartella temporanea del Mac. Per immagini molto compresse tieni liberi indicativamente 20–25 GB sul Mac. Puoi annullare durante questa fase.
5. **La conferma elimina tutte le partizioni e i dati dell’unità.** Controlla modello, capacità e identificatore. Digita l’identificatore richiesto, ad esempio `disk5`, solo se corrisponde alla chiavetta che intendi cancellare.
6. Lascia collegata la chiavetta fino alla conferma di espulsione. In caso di errore dopo la formattazione, considera il supporto incompleto ed espellilo dal Finder prima di scollegarlo.
7. Sul computer di destinazione seleziona l’unità USB dal menu di avvio UEFI.

## Requisiti

Il pacchetto generato da GitHub Actions è universale per Mac Apple Silicon e Intel. Le librerie Qt sono incluse nel pacchetto. La firma è locale, senza notarizzazione Apple.

Per `sources/install.wim` o `sources/install.esd` oltre il limite FAT32 serve `wimlib-imagex`. Per installarlo con Homebrew esegui `brew install wimlib`. L’app cerca l’eseguibile in `/opt/homebrew/bin`, `/usr/local/bin` e `/opt/local/bin`. Se macOS richiede accesso ai volumi rimovibili, consentilo per poter scrivere i file. L’app usa le autorizzazioni dell’utente corrente e non richiede di avviare Qt come root.

## Compilazione con qmake

Usa Xcode con gli strumenti da riga di comando e Qt 6 per macOS con Widgets e Concurrent. Apri `WinUSB.pro` in Qt Creator, seleziona il kit macOS e compila. Oppure esegui questi comandi dalla directory dei sorgenti, adattando il percorso di Qt.

```sh
QT_BIN="$HOME/Qt/6.8.3/macos/bin"
mkdir -p build
cd build
"$QT_BIN/qmake" ../WinUSB.pro
make -j4
open WinUSB.app
```

Per includere le librerie Qt in una build locale esegui `"$QT_BIN/macdeployqt" WinUSB.app -codesign=-` dalla cartella di build.

## Test senza formattazione

Dalla cartella di build puoi eseguire i seguenti controlli. Nessun comando da terminale dell’app permette di cancellare un disco.

```sh
./WinUSB.app/Contents/MacOS/WinUSB --self-test
./WinUSB.app/Contents/MacOS/WinUSB --list-usb
./WinUSB.app/Contents/MacOS/WinUSB --check-iso "/percorso/Windows.iso"
```

## Come funziona

L’app monta l’ISO in sola lettura con hdiutil. Se necessario divide l’immagine di installazione in parti da 3800 MiB. Per le immagini con compressione solida esporta prima tutte le edizioni in un WIM LZX. Ricontrolla l’identificatore IOKit subito prima della cancellazione. Usa diskutil per creare una partizione FAT32 su MBR chiamata WINSETUP, copia i file e ne verifica la dimensione. Per gli SWM generati esegue anche `wimlib-imagex verify`. Al termine espelle l’unità.

Riferimento per FAT32 e immagini divise in SWM nella [guida Microsoft alla creazione di un supporto USB](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/install-windows-from-a-usb-flash-drive?view=windows-11).

## Opzioni Windows 11 e avanzamento (1.1)

Prima di creare la chiavetta puoi chiedere a Windows Setup di ignorare uno o più controlli hardware tra TPM 2.0, Secure Boot e RAM minima. Tutte le caselle sono inizialmente vuote. Con almeno una selezione WinUSB crea nella radice della chiavetta un file `autounattend.xml` per la fase windowsPE, con le sole opzioni selezionate e l’architettura dell’ISO. Se l’ISO contiene già un file di risposta nella radice, la personalizzazione viene bloccata prima della formattazione.

Avvia il PC dalla chiavetta. La funzione è pensata per installazioni da USB e può dipendere dalla versione di Windows Setup. Restano invariati i requisiti della CPU e le impostazioni del firmware. L’installazione su hardware incompatibile può non essere supportata. Il metodo usa le stesse tre opzioni LabConfig previste dal [codice di Rufus](https://github.com/pbatard/rufus/blob/master/src/wue.c).

La barra e la percentuale appaiono solo durante la verifica o la creazione. Alla fine resta visibile il messaggio di esito. La percentuale complessiva è una stima per fasi. Durante la copia vengono mostrati anche i byte trasferiti e il file corrente. La percentuale può rimanere ferma durante l’attesa di conferma e quando gli strumenti di sistema non comunicano progressi. Nella creazione il 100% indica che l’unità è stata espulsa. Con **Verifica ISO** il 100% indica solo il completamento del controllo dell’immagine.

## Configurazione iniziale e privacy (1.2)

Tutte le opzioni sono facoltative. Per preparare un PC senza connessione e senza account Microsoft seleziona insieme **Configura senza Internet** e **Usa un account locale**. Durante il primo avvio scollega Ethernet e non connetterti al Wi-Fi. Crea nome utente e password sul PC. Nessuna credenziale viene scritta sulla chiavetta.

La prima opzione richiede di saltare la configurazione wireless. La seconda nasconde la schermata di accesso Microsoft. Entrambe impostano BypassNRO nella fase specialize. Alcune build possono ignorare queste richieste o richiedere comunque l’accesso online.

- **Salta le impostazioni rapide** usa [ProtectYourPC con valore 3](https://learn.microsoft.com/en-us/windows-hardware/customize/desktop/unattend/microsoft-windows-shell-setup-oobe-protectyourpc) al primo avvio.
- **Solo dati diagnostici necessari** imposta AllowTelemetry a 1. I dati obbligatori restano attivi.
- **Disattiva ID pubblicitario** applica il criterio DisabledByGroupPolicy nella chiave AdvertisingInfo.

I due criteri agiscono sul PC installato e possono risultare gestiti dall’organizzazione nelle impostazioni di Windows. Le edizioni che non supportano tali criteri potrebbero ignorarli. Vedi la [guida Microsoft alla privacy](https://learn.microsoft.com/en-us/windows/privacy/manage-connections-from-windows-operating-system-components-to-microsoft-services). Il test automatico controlla le 256 combinazioni di opzioni per ciascuna architettura e la sintassi XML, senza avviare Windows.
