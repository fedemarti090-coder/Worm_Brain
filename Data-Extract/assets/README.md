# Neuron position assets

`data/neuron_positions.csv` contains the soma position of each neuron with an
available MorphML morphology. Coordinates are copied from the `Soma` segment
in `Data-Raw/new/CElegansNeuroML/CElegans/generatedMorphML`; they are not
averaged from the neuron's branches or transformed by this exporter.

The `x`, `y`, and `z` values use the global coordinate frame and micrometers
(`µm`) of those MorphML files. Negative or unusually large values are retained
as supplied by the source data.

Regenerate the CSV from the repository root with:

```powershell
python Data-Extract/assets/generate_neuron_positions.py
```

The default output is `data/neuron_positions.csv`. Use `--source` and
`--output` to select different folders or a destination.

To normalize names in both prepared CSV files, run:

```powershell
python Data-Extract/assets/normalize_neuron_names.py
```
