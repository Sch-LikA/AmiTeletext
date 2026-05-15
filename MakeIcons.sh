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
; Requires MakeIcon from SYS:Tools/ (AmigaOS 3.x default).
; AddToolTypes (C:AddToolTypes) is used if present; otherwise tooltypes must be
; set manually via Workbench → select icon → Icons → Information.
; This script creates the generic fallback icon art for both the application
; and the Installer project icon. Import custom artwork only after running it,
; otherwise rerunning this script may replace your custom art. After running,
; open the icons' Information windows and verify the expected settings.

; 1. Create a bare tool icon for the application binary.
IF NOT EXISTS AmiTeletext
  ECHO "WARNING: AmiTeletext binary not found in the current directory."
  ECHO "Copy the AmiTeletext binary here first, then re-run MakeIcons.sh"
  SKIP end_app_icon
ENDIF
IF EXISTS AmiTeletext.info
  ASK "AmiTeletext.info already exists. Delete and recreate it?"
  IF NOT WARN
    ECHO "Keeping existing AmiTeletext.info."
    SKIP end_app_icon
  ENDIF
  Delete >NIL: AmiTeletext.info
ENDIF
MakeIcon AmiTeletext
IF WARN
  ECHO "WARNING: MakeIcon failed for AmiTeletext — create or import the icon manually."
ELSE
  ECHO "AmiTeletext.info created."
  ; STACK is stored as a tooltype in the icon so Workbench picks it up.
  IF EXISTS C:AddToolTypes
    AddToolTypes >NIL: AmiTeletext STACK=65536
    ECHO "Tooltype set: STACK=65536"
  ELSE
    ECHO "NOTE: AddToolTypes not found. Set this tooltype manually via Workbench Information:"
    ECHO "  STACK=65536"
  ENDIF
ENDIF
LAB end_app_icon

; 2. Create an Installer project icon for the Install script.
IF NOT EXISTS Install
  ECHO "WARNING: Install script not found in the current directory — skipping Install.info creation."
  SKIP end_install_icon
ENDIF
IF EXISTS Install.info
  ASK "Install.info already exists. Delete and recreate it?"
  IF NOT WARN
    ECHO "Keeping existing Install.info."
    SKIP end_install_icon
  ENDIF
  Delete >NIL: Install.info
ENDIF
MakeIcon Install
IF WARN
  ECHO "WARNING: MakeIcon failed for Install — create or import the icon manually."
ELSE
  ECHO "Install.info created."
  ; Installer requires APPNAME and the project icon to match the script name.
  IF EXISTS C:AddToolTypes
    AddToolTypes >NIL: Install APPNAME=AmiTeletext
    AddToolTypes >NIL: Install SCRIPT=Install
    AddToolTypes >NIL: Install DEFUSER=NOVICE
    AddToolTypes >NIL: Install MINUSER=NOVICE
    ECHO "Tooltypes set on Install.info."
  ELSE
    ECHO "NOTE: AddToolTypes not found. Set these tooltypes manually via Workbench Information:"
    ECHO "  APPNAME=AmiTeletext"
    ECHO "  SCRIPT=Install"
    ECHO "  DEFUSER=NOVICE"
    ECHO "  MINUSER=NOVICE"
  ENDIF
ENDIF
LAB end_install_icon

ECHO "Done."
