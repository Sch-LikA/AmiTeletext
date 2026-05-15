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

; 1. Create a bare project icon for the application binary.
MakeIcon >NIL: AmiTeletext TYPE=TOOL

IF NOT WARN
  ECHO "AmiTeletext.info created."
ELSE
  ECHO "ERROR: MakeIcon failed. Is SYS:Tools/MakeIcon available?"
  QUIT 10
ENDIF

; 2. Set the stack size and default tooltypes.
;    STACK is stored as a tooltype in the icon so Workbench picks it up.
AddToolTypes >NIL: AmiTeletext STACK=65536
AddToolTypes >NIL: AmiTeletext CHANNEL=rtsun
AddToolTypes >NIL: AmiTeletext PAGE=100

ECHO "Tooltypes set: STACK=65536 CHANNEL=rtsun PAGE=100"

; 3. Create an Installer project icon for the Install script.
MakeIcon >NIL: Install TYPE=PROJECT

IF NOT WARN
  ECHO "Install.info created."
ELSE
  ECHO "ERROR: MakeIcon failed while creating Install.info."
  QUIT 10
ENDIF

; Installer requires APPNAME and normally expects the project icon to match the
; script name. SCRIPT=Install keeps that explicit for icon editors that expose it.
AddToolTypes >NIL: Install APPNAME=AmiTeletext
AddToolTypes >NIL: Install SCRIPT=Install
AddToolTypes >NIL: Install DEFUSER=NOVICE
AddToolTypes >NIL: Install MINUSER=NOVICE

ECHO "Tooltypes set on Install.info: APPNAME=AmiTeletext SCRIPT=Install DEFUSER=NOVICE MINUSER=NOVICE"
ECHO "Set the default tool of Install.info to Installer if your icon editor or MakeIcon setup does not do this automatically."
ECHO "Done. You can now double-click AmiTeletext or the Install script from Workbench."
