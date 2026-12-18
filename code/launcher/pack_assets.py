"""Make one reproducible pak01.pk3 for all release platforms."""
from pathlib import Path
import argparse
from package import pack


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2] / "content" / "pak01"
    files = {path.relative_to(root).as_posix(): path.read_bytes()
             for path in root.rglob("*") if path.is_file() and not path.is_symlink()}
    if not files.get("qla_default.cfg"):
        raise ValueError("Missing qla_default.cfg")
    data = pack(files)
    args.output.parent.mkdir(exist_ok=True, parents=True)
    args.output.write_bytes(data)


if __name__ == "__main__":
    main()
