# WormBrain

**Un banco di lavoro interattivo per esplorare il connectoma di *Caenorhabditis elegans*.**

WormBrain raccoglie dati di posizione neuronale e connessione sinaptica in due
prototipi sperimentali: una GUI C++ per esplorare la rete e una simulazione 3D
separata basata su Electron e Three.js. La prima applica stimoli controllati e
visualizza il connectoma; la seconda collega input tattili, muscoli e movimento
del verme.

> **Stato del progetto:** prototipo di ricerca e visualizzazione. La dinamica
> implementata è didattica e non è un modello biofisico validato né una
> ricostruzione predittiva del comportamento dell'animale.

<p align="center">
  <img src="doc/img/Video%20Project%2013.gif" alt="Animazione dimostrativa di WormBrain" width="900">
</p>

## In breve

- **Dati:** CSV di neuroni, posizioni dei soma, connessioni chimiche ed
  elettriche.
- **Stimoli C++:** `NONE`, `ALL`, `ANTERIOR` e `PULSE`, con intensità regolabile.
- **Simulazione:** integrazione discreta di potenziali, soglia di spike,
  propagazione sinaptica e attivazione degli effettori.
- **Interfaccia C++:** grafici live, verme 2D schematico e finestra del connectoma.
- **Prototipo 3D:** Electron, Three.js, input tattili, locomozione e riflesso al click.
- **Implementazione C++:** C++20, GLFW, OpenGL 3, Dear ImGui e ImPlot.

## La GUI

La GIF in apertura mostra l'applicazione in esecuzione. La schermata seguente
riunisce i grafici, il verme articolato e il grafo del connectoma:

![WormBrain con grafici live e finestra del connectoma](doc/img/img-5.png)

La finestra **Stimoli** controlla l'ingresso. La finestra **WormBrain Live
Plots** mostra l'andamento temporale. **Connectoma del verme** è una finestra
separata: può essere mostrata o nascosta con la casella nel pannello Stimoli,
spostata e ridimensionata come una normale finestra ImGui.

### Modalità di stimolazione

La cartella [`brain/data/img/`](brain/data/img/) contiene anteprime delle
modalità disponibili nell'interfaccia. Le immagini sono schermate illustrative
delle sessioni di simulazione.

<table>
  <thead>
    <tr>
      <th>Modalità</th>
      <th>Ingresso applicato</th>
      <th>Anteprima</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><code>NONE</code></td>
      <td>Nessuna corrente esterna. L'attività interna e gli stati già accumulati possono comunque decadere nel tempo.</td>
      <td><img src="brain/data/img/NONE.png" alt="Modalità NONE" width="320"></td>
    </tr>
    <tr>
      <td><code>ALL</code></td>
      <td>Stimola tutti i neuroni riconosciuti come sensoriali.</td>
      <td><img src="brain/data/img/ALL.png" alt="Modalità ALL" width="320"></td>
    </tr>
    <tr>
      <td><code>ANTERIOR</code></td>
      <td>Stimola i sensori il cui identificativo inizia con <code>ADF</code>, <code>ADL</code>, <code>AFD</code>, <code>ALM</code>, <code>ASE</code>, <code>ASG</code>, <code>ASH</code>, <code>ASI</code>, <code>ASJ</code>, <code>ASK</code>, <code>AUA</code> o <code>AVG</code>.</td>
      <td><img src="brain/data/img/ANTERIOR.png" alt="Modalità ANTERIOR" width="320"></td>
    </tr>
    <tr>
      <td><code>PULSE</code></td>
      <td>Stimola tutti i neuroni sensoriali per 10 step, poi resta spento per 20 step; il ciclo si ripete ogni 30 step.</td>
      <td><img src="brain/data/img/PULSE.png" alt="Modalità PULSE" width="320"></td>
    </tr>
  </tbody>
</table>

Il controllo **Intensita'** regola la corrente esterna nell'intervallo
`0–15` (valore iniziale `4`). L'ingresso viene azzerato e ricalcolato a ogni
step in base alla modalità selezionata. Il numero di sensori e gli spike del
passo corrente sono mostrati nel pannello.

### Grafici e corpo 2D

Il pannello live contiene:

1. **Muscoli (D vs V):** media dell'attivazione degli effettori dorsali e
   ventrali.
2. **Curvatura (D - V) & Spike:** differenza tra le medie muscolari e numero
   di neuroni che hanno superato la soglia nello step.
3. **Verme 2D:** catena di 20 segmenti a lunghezza fissa. L'onda di curvatura
   usa la differenza D–V e gli spike, con ritardo spaziale e smorzamento dalla
   testa verso la coda. La risposta visuale è aggiornata allo step corrente e
   resta confinata nell'area dedicata sotto i grafici.

I grafici conservano gli ultimi **1.024 campioni** in un buffer circolare e
mostrano una finestra temporale di **200 step**. La scala verticale si adatta ai
valori osservati per rendere leggibili anche le attivazioni più piccole.

La vista del corpo è una **visualizzazione schematica**: non è una simulazione
meccanica dei muscoli o della locomozione. Un esempio di schermata:

![Grafici live e verme segmentato](doc/img/img-4.png)

### Finestra del connectoma

Il grafo usa i neuroni con posizione disponibile come nodi e le connessioni
neurone-neurone come archi. Il layout 2D proietta la coordinata longitudinale
`y` sull'asse orizzontale e una combinazione delle coordinate `z` e `x`
sull'asse verticale; non è una vista anatomica 3D.

- I colori distinguono neuroni sensoriali, motori e interneuroni.
- Le sinapsi chimiche e quelle elettriche hanno colori diversi.
- I neuroni attivi nello step corrente sono evidenziati.
- Passando il puntatore su un nodo si leggono nome e tipo.
- **Solo sinapsi con neuroni attivi** filtra il grafo per mettere in evidenza
  gli archi con almeno un estremo che ha generato uno spike.

La visualizzazione del connectoma mostra solo gli archi tra neuroni caricati:
le connessioni verso gli effettori non sono rappresentate come nodi del grafo.

<p align="center">
  <img src="doc/img/Video%20Project%2012.gif" alt="Animazione dimostrativa di WormBrain" width="900">
</p>


## Metodo della simulazione

### Caricamento e associazione dei dati

`LoadData` carica neuroni e connessioni dai CSV e costruisce gli indici usati
dalla simulazione. Gli identificativi sono normalizzati in memoria: spazi
esterni rimossi, lettere convertite in maiuscolo e zeri iniziali del suffisso
numerico eliminati (per esempio `DA01` diventa `DA1`).

Per ogni riga di connessione:

- `Source` deve corrispondere a un neurone con posizione, altrimenti la riga
  viene saltata;
- `Target` è collegato a un neurone se ha un indice disponibile, altrimenti è
  trattato come effettore;
- `Weight` è il peso numerico;
- `Type` distingue `chemical` da `electrical`.

### Dinamica discreta

La funzione `stepNetwork` aggiorna la rete una volta per frame. Per ogni
neurone, la variazione di potenziale segue una forma semplificata:

```text
Δeᵢ = (−leak · eᵢ + I_ext,ᵢ) · dt
```

Il prototipo usa `dt = 0.1`, `leak = 0.35` e soglia `1.0`. Quando il potenziale
previsto raggiunge la soglia, il neurone genera uno spike e il suo potenziale
viene azzerato. I potenziali non attivi hanno un limite inferiore di `−2.0`.

- **Sinapsi chimiche:** quando il neurone presinaptico genera uno spike,
  aggiungono al neurone bersaglio il peso moltiplicato per `weight_scale`
  (`0.02`).
- **Sinapsi elettriche:** trasferiscono attività in funzione della differenza
  di potenziale tra i due estremi, con accoppiamento proporzionale al peso e a
  `dt`.
- **Effettori:** la loro attivazione decade con `effectorLeak = 0.85`; gli
  ingressi sinaptici aggiornano l'attivazione quando il neurone collegato è
  attivo.

Questi parametri descrivono l'implementazione software, non costanti
fisiologiche calibrate. Lo step è fisso e non viene ricavato dal tempo reale:
la velocità temporale apparente dipende anche dal frame rate della finestra.

## Simulazione 3D interattiva (Electron e Three.js)

La cartella [`sim/`](sim/) contiene un prototipo 3D separato dalla GUI C++.
Carica `data/neuron-positions.csv` e `data/sinapsi-list.csv` tramite il processo
principale Electron, quindi esegue in JavaScript la dinamica discreta della
rete descritta sopra. Il pannello mostra neuroni, sinapsi, input tattili,
spike, attivazione muscolare e drive locomotorio.

<p align="center">
  <img src="doc/img/Video%20Project%2014.gif" alt="Video della simulazione 3D del verme" width="900">
</p>

Per avviarlo su Windows, dalla root del repository:

```powershell
Set-Location .\sim
npm install
npm start
```

`npm install` serve solo alla prima configurazione o dopo modifiche alle
dipendenze.

### Input sensoriali e movimento

In questo prototipo non viene applicato lo stimolo automatico `ALL`: la rete
riceve input dall'ambiente. Il contatto del corpo con il terreno alimenta i
recettori tattili ALM/AVM nella regione anteriore e PLM/PVM in quella
posteriore. Un click sinistro sul corpo produce un riflesso: il verme scatta
via dal lato colpito, si solleva e genera un breve segnale tattile ai neuroni
della regione selezionata.

L'attività degli effettori muscolari controlla l'ampiezza di un'onda laterale
che percorre il corpo; quando il verme ha trazione sul terreno, l'onda produce
avanzamento. Senza attività muscolare o senza contatto col suolo non c'è spinta.

La locomozione è una semplificazione cinematica: il movimento in avanti è
ricavato dall'attività muscolare e dal contatto, non da una risoluzione completa
delle forze, dell'attrito o della biomeccanica. Il modello neurale e i
parametri motori restano sperimentali e non calibrati biologicamente.

## Dati e risultati del dataset incluso

Il dataset distribuito contiene:

| Risorsa | Contenuto |
| --- | --- |
| `data/neuron-positions.csv` | Identificativo, tipo e coordinate del soma (`x`, `y`, `z`). |
| `data/sinapsi-list.csv` | Estremi, peso e tipo delle connessioni. |
| `Data-Raw/new/CElegansNeuroML/` | Sorgenti NeuroML/MorphML usate per l'estrazione delle posizioni. |
| `Data-Raw/old/` | Sorgenti e formati storici conservati nel repository. |

Con i file attualmente inclusi, l'applicazione carica **302 neuroni** e
riconosce **61 neuroni sensoriali**. Il CSV delle connessioni contiene **7.379
righe**; **446** vengono scartate perché la sorgente non compare nel file delle
posizioni. Le restanti **6.933** connessioni includono bersagli neuronali ed
effettori; il grafo visualizza **5.806 archi neurone-neurone**. I conteggi
possono cambiare se i CSV vengono sostituiti o rigenerati.

Le coordinate rappresentano i punti del soma estratti dai segmenti `Soma` dei
file MorphML, conservati nel riferimento globale della sorgente e in
micrometri (`µm`). Non sono medie dei rami neuronali e non vengono trasformate
dallo script di estrazione.

### Mappatura spaziale di neuroni e connessioni

Il file delle posizioni associa ogni identificativo neuronale alle coordinate
del soma; il CSV sinaptico usa gli stessi identificativi nei campi `Source` e
`Target`. Questa corrispondenza permette di collocare i neuroni nello spazio e
di tracciare gli archi del connectoma. Le immagini seguenti mostrano due viste
esplorative dei dati: il connectoma disposto lungo il corpo e la distribuzione
spaziale dei neuroni con quelli motori evidenziati.

<p align="center">
  <img src="test/img/img-0.png" alt="Connectoma di C. elegans disposto nello spazio" width="49%">
  <img src="test/img/img-1.png" alt="Distribuzione spaziale dei neuroni motori evidenziati" width="49%">
</p>

### Esplorazione delle morfologie

Il repository conserva anche una visualizzazione 3D sperimentale delle
morfologie colorate per tipo neuronale. È un artefatto esplorativo distinto
dalla GUI live descritta sopra:

![Esplorazione 3D delle morfologie neuronali di C. elegans](doc/img/img-0.png)

## Avvio su Windows

### Prerequisiti

- Windows con PowerShell;
- `g++` dalla toolchain **MSYS2 UCRT64**;
- GLFW disponibile nei percorsi UCRT64 previsti dallo script;
- le sorgenti vendorizzate di Dear ImGui e ImPlot in `brain/third_party/`.

Le dipendenze ImGui e ImPlot non richiedono un package manager. Per avviare
l'applicazione, dalla directory principale del repository:

```powershell
Set-Location .\brain
.\build.ps1
```

Lo script compila i sorgenti modificati, effettua il linking e avvia
`wormbrain.exe`. È importante eseguirlo da `brain/`: i percorsi dei CSV
dell'applicazione sono relativi alla directory di lavoro e puntano a `..\data`.
La finestra si chiude con il pulsante **X**.

La cache di `build.ps1` confronta le date dei file `.cpp` con gli oggetti in
`brain/build/obj/`. Non rileva automaticamente tutte le modifiche ai soli
header: dopo un cambiamento header-only, forza la ricompilazione rimuovendo
l'oggetto relativo in `build/obj/` oppure modificando il `.cpp` che lo include.

## Rigenerare e preparare i dati

Lo script MorphML usa la sola libreria standard di Python. Dalla root:

```powershell
python Data-Extract/assets/generate_neuron_positions.py
```

Per generare direttamente il nome di file letto dalla GUI:

```powershell
python Data-Extract/assets/generate_neuron_positions.py `
  --output data/neuron-positions.csv
```

È possibile selezionare esplicitamente anche la cartella MorphML:

```powershell
python Data-Extract/assets/generate_neuron_positions.py `
  --source Data-Raw/new/CElegansNeuroML/CElegans/generatedMorphML `
  --output data/neuron-positions.csv
```

**Nota sui nomi:** il generatore, senza `--output`, scrive
`data/neuron_positions.csv` (underscore), mentre il loader della GUI legge
`data/neuron-positions.csv` (trattino). L'opzione `--output` qui sopra evita
questa discrepanza. Il loader normalizza comunque gli identificativi in
memoria; lo script opzionale `normalize_neuron_names.py` lavora sui file
`data/neuron_positions.csv` e `data/sinapsi-list.csv`.

```powershell
python Data-Extract/assets/normalize_neuron_names.py
```

La generazione delle posizioni estrae il segmento `Soma` da ogni morfologia
MorphML valida. Le opzioni `--source` e `--output` consentono di cambiare
rispettivamente origine e destinazione.

## Organizzazione del repository

```text
WormBrain/
├── brain/
│   ├── main.cpp                 # finestra, controlli e loop della simulazione
│   ├── src/
│   │   ├── LoadData.hpp         # parsing CSV e associazione degli indici
│   │   ├── Network.hpp         # aggiornamento della rete a ogni step
│   │   ├── Primitive.hpp       # neuroni, sinapsi ed effettori
│   │   └── Renderer.hpp        # grafici, corpo 2D e grafo del connectoma
│   ├── data/
│   │   ├── stimoli.txt         # promemoria delle modalità di input
│   │   └── img/                # anteprime delle modalità di stimolo
│   ├── build.ps1
│   └── third_party/            # Dear ImGui e ImPlot
├── data/                       # CSV consumati dall'applicazione
├── Data-Raw/                   # sorgenti neuroanatomiche e dati storici
├── Data-Extract/
│   ├── assets/                 # estrazione e normalizzazione dei CSV
│   ├── json/                   # morfologie già estratte
│   ├── neural-network/         # prototipi di rete
│   └── visual/                 # prototipi di visualizzazione
├── sim/                        # prototipo 3D Electron/Three.js
│   ├── main.js                 # finestra Electron e caricamento CSV via IPC
│   ├── preload.js              # API IPC esposta al renderer
│   └── public/
│       ├── render.js           # scena, rete, input e loop di simulazione
│       └── class/
│           ├── neural-network.js # parser CSV e dinamica discreta JS
│           ├── worm.js         # collisioni, muscoli, locomozione e riflesso
│           └── world.js        # terreno procedurale
└── doc/
    ├── img/                    # schermate e animazione dimostrativa
    └── roadmap.txt
```

## Limiti e sviluppi possibili

WormBrain è una piattaforma esplorativa, non un digital twin. In particolare:

- la copertura dipende dall'intersezione fra neuroni con posizione e sorgenti
  presenti nel CSV sinaptico;
- il grafo è una proiezione 2D di coordinate 3D e sovrappone neuroni vicini;
- la simulazione non modella cinetiche ioniche, ritardi sinaptici biologici,
  plasticità o parametri calibrati sperimentalmente;
- la catena 2D illustra una risposta motoria, ma non risolve forze, geometria
  corporea o contatto con l'ambiente;
- la locomozione 3D è cinematica e usa solo il contatto col terreno e gli
  effettori disponibili; non rappresenta una locomozione biologica validata;
- alcuni prototipi Python in `Data-Extract/` sono legacy e possono richiedere
  percorsi o dipendenze aggiuntive; non esiste un `requirements.txt` comune.

Sviluppi naturali sono l'aggiunta di filtri per classi di neuroni e circuiti,
una visualizzazione spaziale 3D interattiva del grafo, una parametrizzazione
biologica verificabile e test automatici per il caricamento e la propagazione
sinaptica.

## Crediti e provenienza

Le morfologie e le posizioni provengono dai file MorphML conservati in
`Data-Raw/new/CElegansNeuroML/`; il CSV delle connessioni e gli altri dati
storici sono inclusi nelle rispettive cartelle del repository. Per dettagli
sull'estrazione delle posizioni e sul riferimento delle coordinate, vedere
[`Data-Extract/assets/README.md`](Data-Extract/assets/README.md).
