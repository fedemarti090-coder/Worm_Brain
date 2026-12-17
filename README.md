# WormBrain

WormBrain raccoglie dati e piccoli strumenti per esplorare il connectoma di
*Caenorhabditis elegans*: morfologie dei neuroni, posizioni dei soma,
connessioni sinaptiche e visualizzazioni sperimentali.

Il progetto e' ancora in fase esplorativa: gli script non costituiscono
un'applicazione unica e alcune visualizzazioni legacy usano percorsi o nomi
che devono essere aggiornati prima dell'esecuzione.

## Struttura

- `data/` - CSV pronti per l'analisi:
  - `sinapsi-list.csv`: connessioni con colonne `Source`, `Target`, `Weight`,
    `Type` (tipi `chemical` ed `electrical`).
  - `neuron_positions.csv`: tipo e coordinate `x`, `y`, `z` del soma.
- `Data-Raw/` - sorgenti:
  - `new/CElegansNeuroML/`: progetto NeuroML con morfologie MorphML e altri
    dati del connectoma.
  - `old/`: dataset e formati precedenti, tra cui `NeuronConnect.csv`,
    `brain.net.nml` e `celegans277.mat`.
- `Data-Extract/` - script di estrazione, dati derivati e prototipi:
  - `assets/generate_neuron_positions.py`: genera il CSV delle posizioni
    leggendo direttamente i file MorphML.
    - `assets/normalize_neuron_names.py`: uniforma nomi nei due CSV in `data/`.
  - `assets/README.md`: dettagli sulla provenienza e sul riferimento delle
    coordinate.
  - `json/`: morfologie JSON gia' estratte.
  - `elab.py`: estrattore MorphML-to-JSON legacy.
  - `neural-network/`: prototipi per la rete e la visualizzazione su griglia.
  - `visual/`: prototipi di visualizzazione 3D.

## Rigenerare le posizioni

Dalla cartella principale del repository:

```powershell
python Data-Extract/assets/generate_neuron_positions.py
```

Il comando legge i MorphML da
`Data-Raw/new/CElegansNeuroML/CElegans/generatedMorphML/` e scrive
`data/neuron_positions.csv`. Usa solo la libreria standard di Python.

Ogni riga rappresenta un neurone con una morfologia sorgente. Le coordinate
sono quelle del segmento `Soma`, in micrometri (`um`), mantenute come nel file
di origine senza medie o trasformazioni. La generazione corrente produce 302
posizioni.

Per specificare manualmente input e output:

```powershell
python Data-Extract/assets/generate_neuron_positions.py `
  --source Data-Raw/new/CElegansNeuroML/CElegans/generatedMorphML `
  --output data/neuron_positions.csv
```

## Normalizzare i nomi

Per rimuovere spazi superflui e uniformare i suffissi numerici (ad esempio
`DA01` -> `DA1`) in entrambi i CSV:

```powershell
python Data-Extract/assets/normalize_neuron_names.py
```

Il comando modifica `Source` e `Target` in `data/sinapsi-list.csv` e `neuron`
in `data/neuron_positions.csv`. E' idempotente: puo' essere eseguito piu'
volte senza cambiare ulteriormente i nomi gia' normalizzati.

## Relazione tra connessioni e posizioni

`sinapsi-list.csv` descrive archi: `Source` e `Target` sono i neuroni o le altre
entita' connesse, `Weight` e' il peso e `Type` distingue connessioni chimiche
ed elettriche. `neuron_positions.csv` descrive invece i nodi per cui e'
disponibile una morfologia. Per disegnare una connessione nello spazio si
associano le coordinate una volta a `Source` e una volta a `Target`. La normalizzazione
rimuove gli zeri iniziali nei suffissi numerici e gli spazi ai bordi dei nomi.
Rimane una differenza di copertura: alcune entita' delle connessioni non hanno
una riga di posizione, quindi l'unione deve prevedere coordinate mancanti.

## Script legacy e note

- `Data-Extract/elab.py` e gli script in `neural-network/` e `visual/` sono
  prototipi; alcuni hanno percorsi assoluti o riferimenti ai vecchi nomi dei
  file CSV.
- `watch-neurons-sinapsi.py` limita la morfologia a un sottoinsieme di neuroni
  e calcola posizioni medie dai segmenti: non usa il CSV dei soma come
  riferimento spaziale definitivo.
- `network.py` disegna una matrice su una griglia astratta, non usa le
  coordinate 3D dei soma.
- I prototipi di visualizzazione richiedono librerie Python come NumPy,
  pandas, Matplotlib o Plotly; non e' presente un file `requirements.txt`.

Prima di usare questi prototipi con i dati attuali, aggiornare i percorsi e
verificare la corrispondenza dei nomi fra connessioni e morfologie.
