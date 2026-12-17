import csv
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
DATA_FOLDER = ROOT / "data"
NAME_PATTERN = re.compile(r"^([A-Za-z]+)0+([1-9][0-9]*)$")


def normalize_name(value: str) -> str:
    value = value.strip()
    return NAME_PATTERN.sub(r"\1\2", value)


def normalize_csv(path: Path, name_columns: tuple[str, ...]) -> int:
    with path.open("r", newline="", encoding="utf-8-sig") as source:
        reader = csv.DictReader(source)
        if reader.fieldnames is None:
            raise ValueError(f"CSV has no header: {path}")

        missing_columns = set(name_columns) - set(reader.fieldnames)
        if missing_columns:
            raise ValueError(f"Missing columns in {path}: {sorted(missing_columns)}")

        rows = list(reader)

    changed_values = 0
    for row in rows:
        for column in name_columns:
            normalized = normalize_name(row[column])
            if normalized != row[column]:
                changed_values += 1
            row[column] = normalized

    temporary_path = path.with_suffix(path.suffix + ".tmp")
    with temporary_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=reader.fieldnames, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    temporary_path.replace(path)
    return changed_values


def main() -> None:
    changed_synapse_names = normalize_csv(
        DATA_FOLDER / "sinapsi-list.csv", ("Source", "Target")
    )
    changed_position_names = normalize_csv(
        DATA_FOLDER / "neuron_positions.csv", ("neuron",)
    )
    print(
        "Normalized "
        f"{changed_synapse_names} synapse endpoint names and "
        f"{changed_position_names} position names."
    )


if __name__ == "__main__":
    main()
