import json
import re
import sys
from pathlib import Path

def parse_m3u(text):
    stations = []
    pending = None

    for line in text.lstrip("\ufeff").splitlines():
        line = line.strip()

        if line.startswith("#EXTINF:"):
            attrs = dict(
                re.findall(r'([\w-]+)\s*=\s*"([^"]*)"', line)
            )

            name = line.rsplit(",", 1)[-1].strip()

            pending = {
                "name": name,
                "logo": attrs.get("tvg-logo", ""),
                "group": attrs.get("group-title", ""),
                "id": attrs.get("tvg-id", "")
            }

        elif line and not line.startswith("#") and pending:
            if not line.lower().startswith(("http://", "https://")):
                pending = None
                continue

            pending["url"] = line
            stations.append(pending)
            pending = None

    return stations


def main():
    if len(sys.argv) != 2:
        print("Usage: python playlist_parser.py playlist.m3u")
        sys.exit(1)

    source = Path(sys.argv[1])
    text = source.read_text(encoding="utf-8-sig")

    stations = parse_m3u(text)

    # Do not print stream URLs or credentials to the console.
    print(f"Parsed {len(stations)} stations")

    for i, station in enumerate(stations, 1):
        print(f"{i:2}. {station['name']}")

    output = source.with_suffix(".json")
    output.write_text(
        json.dumps(stations, indent=2, ensure_ascii=False),
        encoding="utf-8"
    )

    print(f"Saved station data to {output}")


if __name__ == "__main__":
    main()