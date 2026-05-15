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
; This script creates the generic fallback icon art. Import custom artwork only
; after running it, otherwise rerunning this script may replace your custom art.
; After running, open the icon's Information window and verify Stack = 65536.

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
ECHO "Done. You can now double-click AmiTeletext from Workbench."
