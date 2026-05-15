; Copyright 2026 Marcel Prisi
;
; Licensed under the Apache License, Version 2.0 (the "License");
; you may not use this file except in compliance with the License.
; You may obtain a copy of the License at
;
;     http://www.apache.org/licenses/LICENSE-2.0
;
; Unless required by applicable law or agreed to in writing, software
; distributed under the License is distributed on an "AS IS" BASIS,
; WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
; See the License for the specific language governing permissions and
; limitations under the License.
;

; MakeIcons.sh — Create Workbench icons for AmiTeletext
; Run this script once on the Amiga from the AmiTeletext directory:
;
;   Execute MakeIcons.sh
;
; Requires MakeIcon and AddToolTypes from SYS:Tools/ (AmigaOS 3.x default).
; This script creates the generic fallback icon art for both the application
; and the Installer project icon. Import custom artwork only after running it,
; otherwise rerunning this script may replace your custom art. After running,
; open the icons' Information windows and verify the expected settings.

; 1. Create a bare tool icon for the application binary.
IF NOT EXISTS AmiTeletext
  ECHO "WARNING: AmiTeletext binary not found in the current directory."
  ECHO "Copy the AmiTeletext binary here first, then re-run MakeIcons.sh"
ELSE
  MakeIcon AmiTeletext TYPE=TOOL
  IF WARN
    ECHO "WARNING: MakeIcon failed for AmiTeletext — create or import the icon manually."
  ELSE
    ECHO "AmiTeletext.info created."

    ; 2. Set the stack size.
    ;    STACK is stored as a tooltype in the icon so Workbench picks it up.
    AddToolTypes >NIL: AmiTeletext STACK=65536
    ECHO "Tooltype set: STACK=65536"
  ENDIF
ENDIF

; 3. Create an Installer project icon for the Install script.
IF NOT EXISTS Install
  ECHO "WARNING: Install script not found in the current directory — skipping Install.info creation."
ELSE
  MakeIcon Install TYPE=PROJECT
  IF WARN
    ECHO "WARNING: MakeIcon failed for Install — create or import the icon manually."
  ELSE
    ECHO "Install.info created."

    ; Installer requires APPNAME and normally expects the project icon to match the
    ; script name. SCRIPT=Install keeps that explicit for icon editors that expose it.
    AddToolTypes >NIL: Install APPNAME=AmiTeletext
    AddToolTypes >NIL: Install SCRIPT=Install
    AddToolTypes >NIL: Install DEFUSER=NOVICE
    AddToolTypes >NIL: Install MINUSER=NOVICE
    ECHO "Tooltypes set on Install.info."
  ENDIF
ENDIF

ECHO "Done."
