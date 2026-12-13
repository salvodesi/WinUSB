<p align="center">
  <img src="assets/winusb.png" width="128" height="128" alt="Logo WinUSB">
</p>

<h1 align="center">WinUSB per macOS</h1>

<p align="center">Crea dal Mac una chiavetta USB avviabile per installare Windows su un PC UEFI.</p>

<p align="center">
  <a href="https://github.com/salvodesi/WinUSB/releases/latest/download/WinUSB-macOS-universal.zip"><strong>Scarica WinUSB per Mac Intel e Apple Silicon</strong></a>
</p>

## Come aprire WinUSB

1. Scarica WinUSB dal link qui sopra e fai doppio clic sul file ZIP.
2. Trascina **WinUSB** nella cartella **Applicazioni**.
3. Apri **WinUSB** con un doppio clic. Se macOS chiede l’accesso ai volumi rimovibili, consentilo per poter scrivere sulla chiavetta.

Se macOS non riesce a verificare lo sviluppatore, consulta la [guida Apple per aprire le app in sicurezza](https://support.apple.com/it-it/102445). Se hai scaricato l’app da questa pagina e ti fidi della provenienza, puoi scegliere **Impostazioni di Sistema → Privacy e sicurezza → Apri comunque**.

## Cosa ti serve

- Una chiavetta USB vuota, preferibilmente da **16 GB o più**.
- Un file ISO di Windows sul disco interno del Mac. Scegli **x64** o **ARM64** in base al PC su cui installerai Windows.
- Per le immagini più grandi, circa **20–25 GB liberi** sul Mac per i file temporanei.

WinUSB divide automaticamente i file di installazione troppo grandi per FAT32. Se **Verifica ISO** segnala che manca **wimlib**, installa [Homebrew](https://brew.sh/it/) se necessario, apri il Terminale ed esegui `brew install wimlib`. Poi ripeti la verifica.

## Come creare la chiavetta

> [!WARNING]
> La formattazione cancella **tutti i dati e le partizioni** della chiavetta selezionata. Salva prima i file che vuoi conservare.

1. Collega la chiavetta e premi **Scegli ISO…**. Se hai già aperto l’ISO nel Finder, espelli prima il volume dell’immagine.
2. Premi **Verifica ISO** per controllare i file di avvio e vedere architettura e dimensioni dell’immagine.
3. Seleziona la chiavetta di destinazione. Se non compare, premi **Aggiorna**.
4. Per personalizzare Windows, apri **Opzioni avanzate…**, scegli le preferenze e premi **Applica**. Per l’installazione standard, salta questo passaggio.
5. Premi **Crea chiavetta…**. Controlla modello e capacità, quindi digita l’identificatore richiesto per confermare la cancellazione.
6. Segui la barra di avanzamento. Scollega la chiavetta solo quando WinUSB conferma di averla espulsa.
7. Collega la chiavetta al PC e selezionala dal menu di avvio UEFI per iniziare l’installazione di Windows.

## Opzioni avanzate per Windows 11

| Sezione | Cosa puoi scegliere |
| --- | --- |
| Requisiti hardware | Ignorare singolarmente i controlli su TPM 2.0, Secure Boot e RAM minima di 4 GB. |
| Connessione e account | Configurare Windows senza Internet e usare un account locale. |
| Privacy | Saltare le impostazioni rapide, limitare la diagnostica ai dati necessari e disattivare l’ID pubblicitario. |

Per creare un **account locale senza Internet**, seleziona entrambe le opzioni di connessione e account. Durante la configurazione del PC scollega il cavo di rete e non connetterti al Wi-Fi. Sceglierai nome utente e password direttamente sul PC.

Le opzioni sono inizialmente disattivate. Alcune versioni di Windows possono comunque richiedere hardware compatibile o l’accesso online.
