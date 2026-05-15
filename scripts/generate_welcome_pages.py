#!/usr/bin/env python3

# Copyright 2026 Marcel Prisi
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

import argparse
import base64
import json
from pathlib import Path


HEADER_B64 = "ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgIA=="
COMMAND_ROW_B64 = HEADER_B64


def make_row(control, text):
    width = 40 - len(control)
    padded = text[:width].ljust(width)
    return bytes(control) + padded.encode("ascii")


PAGES = {
    "welcome": {
        "channel": "WELCOME",
        "rows": [
            ([6, 0x1D, 7], "   *** AMITELETEXT ***"),
            ([], ""),
            ([7], " Teletext browser for AmigaOS 3.x"),
            ([], ""),
            ([3], "NAVIGATION"),
            ([7], " * Click a 3-digit number to follow"),
            ([7], " * Prev/Next buttons or arrow keys"),
            ([7], " * Type a page number, press Enter"),
            ([], ""),
            ([3], "FILE"),
            ([7], " * Ctrl+O or File > Open (.json)"),
            ([7], " * EP1 format from api.teletext.ch"),
            ([], ""),
            ([3], "CHANNELS AVAILABLE"),
            ([6], " RTS Un, RTS Deux         (French)"),
            ([6], " SRF 1, SRF Zwei, SRF Info (German)"),
            ([6], " RSI La 1, RSI La 2       (Italian)"),
            ([], ""),
            ([2, 0x1D, 7], "  github.com/your-repo/AmiTeletext"),
            ([], ""),
            ([], ""),
            ([], ""),
            ([], ""),
        ],
    },
    "welcome_fr": {
        "channel": "WELCOME_FR",
        "rows": [
            ([6, 0x1D, 7], "   *** AMITELETEXT ***"),
            ([], ""),
            ([7], " Navigateur teletext pour AmigaOS 3.x"),
            ([], ""),
            ([3], "NAVIGATION"),
            ([7], " * Cliquez un numero a 3 chiffres"),
            ([7], " * Boutons Prec/Suiv ou fleches"),
            ([7], " * Tapez une page, puis Entree"),
            ([], ""),
            ([3], "FICHIER"),
            ([7], " * Ctrl+O ou Fichier > Ouvrir (.json)"),
            ([7], " * Format EP1 depuis api.teletext.ch"),
            ([], ""),
            ([3], "CHAINES DISPONIBLES"),
            ([6], " RTS Un, RTS Deux        (Francais)"),
            ([6], " SRF 1, SRF Zwei, SRF Info (Allemand)"),
            ([6], " RSI La 1, RSI La 2      (Italien)"),
            ([], ""),
            ([2, 0x1D, 7], "  github.com/your-repo/AmiTeletext"),
            ([], ""),
            ([], ""),
            ([], ""),
            ([], ""),
        ],
    },
    "welcome_de": {
        "channel": "WELCOME_DE",
        "rows": [
            ([6, 0x1D, 7], "   *** AMITELETEXT ***"),
            ([], ""),
            ([7], " Teletext-Browser fuer AmigaOS 3.x"),
            ([], ""),
            ([3], "NAVIGATION"),
            ([7], " * Auf 3-stellige Nummer klicken"),
            ([7], " * Zurueck/Weiter oder Pfeiltasten"),
            ([7], " * Seitennummer tippen, dann Enter"),
            ([], ""),
            ([3], "DATEI"),
            ([7], " * Ctrl+O oder Datei > Oeffnen(.json)"),
            ([7], " * EP1-Format von api.teletext.ch"),
            ([], ""),
            ([3], "SENDER VERFUEGBAR"),
            ([6], " RTS Un, RTS Deux       (Franzoes.)"),
            ([6], " SRF 1, SRF Zwei, SRF Info (Deutsch)"),
            ([6], " RSI La 1, RSI La 2      (Italien.)"),
            ([], ""),
            ([2, 0x1D, 7], "  github.com/your-repo/AmiTeletext"),
            ([], ""),
            ([], ""),
            ([], ""),
            ([], ""),
        ],
    },
    "welcome_it": {
        "channel": "WELCOME_IT",
        "rows": [
            ([6, 0x1D, 7], "   *** AMITELETEXT ***"),
            ([], ""),
            ([7], " Browser televideo per AmigaOS 3.x"),
            ([], ""),
            ([3], "NAVIGAZIONE"),
            ([7], " * Clicca un numero a 3 cifre"),
            ([7], " * Prec/Succ o tasti freccia"),
            ([7], " * Digita pagina, poi premi Invio"),
            ([], ""),
            ([3], "FILE"),
            ([7], " * Ctrl+O o File > Apri (.json)"),
            ([7], " * Formato EP1 da api.teletext.ch"),
            ([], ""),
            ([3], "CANALI DISPONIBILI"),
            ([6], " RTS Un, RTS Deux        (Francese)"),
            ([6], " SRF 1, SRF Zwei, SRF Info (Tedesco)"),
            ([6], " RSI La 1, RSI La 2       (Italiano)"),
            ([], ""),
            ([2, 0x1D, 7], "  github.com/your-repo/AmiTeletext"),
            ([], ""),
            ([], ""),
            ([], ""),
            ([], ""),
        ],
    },
}


def build_fixture(channel_name, rows):
    content = b"".join(make_row(control, text) for control, text in rows)
    if len(content) != 23 * 40:
        raise ValueError(f"EP1 content must be 920 bytes, got {len(content)}")

    return {
        "channel": channel_name,
        "pageNumber": 100,
        "nextPage": 100,
        "subpages": [
            {
                "ep1Info": {
                    "data": {
                        "ep1Format": {
                            "header": HEADER_B64,
                            "content": base64.b64encode(content).decode("ascii"),
                            "commandRow": COMMAND_ROW_B64,
                        }
                    }
                }
            }
        ],
    }


def write_page(output_dir, key, spec):
    fixture = build_fixture(spec["channel"], spec["rows"])
    output_path = output_dir / f"{key}_100.json"
    output_path.write_text(json.dumps(fixture, indent=2) + "\n", encoding="ascii")
    return output_path


def main():
    parser = argparse.ArgumentParser(description="Generate localized welcome page fixtures.")
    parser.add_argument(
        "--output-dir",
        default="pages",
        help="Directory where welcome_*_100.json files will be written",
    )
    args = parser.parse_args()

    output_dir = Path(args.output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)

    written = []
    for key, spec in PAGES.items():
        written.append(write_page(output_dir, key, spec))

    for path in written:
        print(path)


if __name__ == "__main__":
    main()