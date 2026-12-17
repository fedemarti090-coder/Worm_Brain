import argparse
import csv
import xml.etree.ElementTree as ET
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_SOURCE = (
    ROOT
    / "Data-Raw"
    / "new"
    / "CElegansNeuroML"
    / "CElegans"
    / "generatedMorphML"
)
DEFAULT_OUTPUT = ROOT / "data" / "neuron_positions.csv"
NAMESPACES = {
    "m": "http://morphml.org/morphml/schema",
    "meta": "http://morphml.org/metadata/schema",
}


def extract_neuron_position(file_path: Path) -> dict[str, str]:
    root = ET.parse(file_path).getroot()
    cell = root.find("m:cells/m:cell", NAMESPACES)
    if cell is None:
        raise ValueError(f"No cell found in {file_path.name}")

    cell_name = cell.get("name", file_path.stem.removesuffix(".morph"))
    notes = cell.find("meta:notes", NAMESPACES)
    neuron_type = "".join(notes.itertext()).strip() if notes is not None else "Unknown"

    soma_cable_ids = {
        cable.get("id")
        for cable in cell.findall("m:cables/m:cable", NAMESPACES)
        if (cable.get("name") or "").strip().casefold() == "soma"
    }
    soma_segments = [
        segment
        for segment in cell.findall("m:segments/m:segment", NAMESPACES)
        if segment.get("cable") in soma_cable_ids
    ]
    if len(soma_segments) != 1:
        raise ValueError(
            f"Expected one Soma segment in {file_path.name}, found {len(soma_segments)}"
        )

    soma = soma_segments[0]
    point = soma.find("m:proximal", NAMESPACES)
    if point is None:
        point = soma.find("m:distal", NAMESPACES)
    if point is None:
        raise ValueError(f"Soma segment has no coordinates in {file_path.name}")

    coordinates = {axis: point.get(axis) for axis in ("x", "y", "z")}
    if any(value is None for value in coordinates.values()):
        raise ValueError(f"Incomplete soma coordinates in {file_path.name}")
    for value in coordinates.values():
        float(value)

    return {"neuron": cell_name, "type": neuron_type, **coordinates}


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Export global soma coordinates from MorphML files to CSV."
    )
    parser.add_argument(
        "--source",
        type=Path,
        default=DEFAULT_SOURCE,
        help="Folder containing *.morph.xml files",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=DEFAULT_OUTPUT,
        help="Destination CSV path",
    )
    args = parser.parse_args()

    morphologies = sorted(args.source.glob("*.morph.xml"))
    if not morphologies:
        raise FileNotFoundError(f"No *.morph.xml files found in {args.source}")

    neurons = [extract_neuron_position(path) for path in morphologies]
    names = [neuron["neuron"] for neuron in neurons]
    if len(names) != len(set(names)):
        raise ValueError("Duplicate neuron names found in the morphology files")

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="", encoding="utf-8") as csv_file:
        writer = csv.DictWriter(csv_file, fieldnames=["neuron", "type", "x", "y", "z"])
        writer.writeheader()
        writer.writerows(sorted(neurons, key=lambda neuron: neuron["neuron"]))

    print(f"Exported {len(neurons)} neurons to {args.output}")


if __name__ == "__main__":
    main()
