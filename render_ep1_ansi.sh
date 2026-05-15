#!/usr/bin/env bash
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

set -euo pipefail

usage() {
  echo "Usage: $0 [--raw] [--ascii-mosaic] [--cycle] [--delay SECONDS] <channel> <page> [subpage_index]" >&2
  echo "Examples:" >&2
  echo "  $0 srf1 100" >&2
  echo "  $0 srf1 100 2" >&2
  echo "  $0 --raw srf1 100 0" >&2
  echo "  $0 --cycle --delay 2 srf1 100" >&2
  exit 1
}

raw_mode=0
ascii_mosaic=0
cycle_mode=0
delay_seconds=2

while [[ $# -gt 0 ]]; do
  case "$1" in
    --raw)
      raw_mode=1
      shift
      ;;
    --ascii-mosaic)
      ascii_mosaic=1
      shift
      ;;
    --cycle)
      cycle_mode=1
      shift
      ;;
    --delay)
      [[ $# -ge 2 ]] || usage
      delay_seconds="$2"
      shift 2
      ;;
    -h|--help)
      usage
      ;;
    --)
      shift
      break
      ;;
    -*)
      echo "Unknown option: $1" >&2
      usage
      ;;
    *)
      break
      ;;
  esac
done

[[ $# -ge 2 && $# -le 3 ]] || usage

channel="$1"
page="$2"
subpage_index="${3:-}"

url="https://api.teletext.ch/channels/${channel}/pages/${page}"
json_file="/tmp/tt_${channel}_${page}.json"
header_file_base="/tmp/tt_${channel}_${page}_header"
content_file_base="/tmp/tt_${channel}_${page}_content"
cmd_file_base="/tmp/tt_${channel}_${page}_cmd"
all_file_base="/tmp/tt_${channel}_${page}_all"

echo "Fetching ${url} ..." >&2
curl -fsS "${url}" -o "${json_file}"

subpage_count="$(jq -r '.subpages | length' "${json_file}")"
if [[ "${subpage_count}" -eq 0 ]]; then
  echo "No subpages found in API response." >&2
  exit 1
fi

validate_subpage_index() {
  local idx="$1"
  [[ "$idx" =~ ^[0-9]+$ ]] || {
    echo "Invalid subpage index: $idx" >&2
    exit 1
  }
  if (( idx < 0 || idx >= subpage_count )); then
    echo "Subpage index out of range: $idx (available: 0..$((subpage_count - 1)))" >&2
    exit 1
  fi
}

decode_subpage() {
  local idx="$1"
  local header_file="${header_file_base}_${idx}.bin"
  local content_file="${content_file_base}_${idx}.bin"
  local cmd_file="${cmd_file_base}_${idx}.bin"
  local all_file="${all_file_base}_${idx}.bin"

  jq -r ".subpages[${idx}].ep1Info.data.ep1Format.header" "${json_file}" | base64 -d > "${header_file}"
  jq -r ".subpages[${idx}].ep1Info.data.ep1Format.content" "${json_file}" | base64 -d > "${content_file}"
  jq -r ".subpages[${idx}].ep1Info.data.ep1Format.commandRow" "${json_file}" | base64 -d > "${cmd_file}"
  cat "${header_file}" "${content_file}" "${cmd_file}" > "${all_file}"
}

render_raw() {
  local all_file="$1"
  perl -e '
sub rowtxt {
  my ($row) = @_;
  my $t = "";
  for my $b (unpack("C*", $row)) {
    my $c = $b & 0x7F;
    $t .= ($c >= 0x20 && $c <= 0x7E) ? chr($c) : ".";
  }
  return $t;
}

my $f = shift @ARGV;
open my $fh, "<:raw", $f or die $!;
my $idx = 0;
while (read($fh, my $row, 40) == 40) {
  my @b = unpack("C*", $row);
  my $hex = join(" ", map { sprintf("%02X", $_) } @b);
  printf "%02d | %s | %s\n", $idx, $hex, rowtxt($row);
  $idx++;
}
print "rows=$idx\n";
' "${all_file}"
}

render_ansi() {
  local all_file="$1"
  local use_ascii_mosaic="$2"
  perl -e '
my $file = shift @ARGV;
my $ascii_mosaic = shift @ARGV;
binmode STDOUT, ":encoding(UTF-8)";
open my $fh, "<:raw", $file or die $!;

sub ansi_seq {
  my ($fg, $bg) = @_;
  return sprintf("\e[%d;%dm", 30 + $fg, 40 + $bg);
}

sub glyph_for_mosaic_unicode {
  my ($c) = @_;
  return " " if $c == 0x20;
  my $v = $c & 0x3F;

  # Teletext 2x3 mosaic mapped to Braille dots (2x4, top 3 rows used):
  # bit0->dot1, bit1->dot2, bit2->dot3, bit3->dot4, bit4->dot5, bit5->dot6
  my $dots = 0;
  $dots |= 0x01 if ($v & 0x01);
  $dots |= 0x02 if ($v & 0x02);
  $dots |= 0x04 if ($v & 0x04);
  $dots |= 0x08 if ($v & 0x08);
  $dots |= 0x10 if ($v & 0x10);
  $dots |= 0x20 if ($v & 0x20);

  return chr(0x2800 + $dots);
}

sub glyph_for_mosaic {
  my ($c) = @_;
  return " " if $c == 0x20;

  if (!$ascii_mosaic) {
    return glyph_for_mosaic_unicode($c);
  }

  my $bits = 0;
  my $x = $c & 0x3F;
  while ($x) {
    $bits += ($x & 1);
    $x >>= 1;
  }
  return "." if $bits <= 1;
  return ":" if $bits == 2;
  return "*" if $bits == 3;
  return "#";
}

my $row_idx = 0;
while (read($fh, my $row, 40) == 40) {
  my @b = unpack("C*", $row);

  # Row state defaults (simplified Level 1 behavior)
  my $fg = 7;
  my $bg = 0;
  my $graphics = 0;
  my $conceal = 0;
  my $hold = 0;
  my $last_glyph = " ";

  my $active = "";
  print sprintf("%02d ", $row_idx);

  for my $byte (@b) {
    my $c = $byte & 0x7F;
    my $out = " ";

    if ($c <= 0x1F) {
      if ($c >= 0x00 && $c <= 0x07) {
        $fg = $c;
        $graphics = 0;
        $conceal = 0;
      } elsif ($c >= 0x10 && $c <= 0x17) {
        $fg = $c - 0x10;
        $graphics = 1;
        $conceal = 0;
      } elsif ($c == 0x18) {
        $conceal = 1;
      } elsif ($c == 0x1C) {
        $bg = 0;
      } elsif ($c == 0x1D) {
        $bg = $fg;
      } elsif ($c == 0x1E) {
        $hold = 1;
      } elsif ($c == 0x1F) {
        $hold = 0;
      }
      $out = " ";
    } else {
      if ($conceal) {
        $out = " ";
      } elsif ($graphics) {
        if ($c == 0x20) {
          $out = $hold ? $last_glyph : " ";
        } else {
          $out = glyph_for_mosaic($c);
          $last_glyph = $out;
        }
      } else {
        $out = ($c >= 0x20 && $c <= 0x7E) ? chr($c) : " ";
      }
    }

    my $seq = ansi_seq($fg, $bg);
    if ($seq ne $active) {
      print $seq;
      $active = $seq;
    }
    print $out;
  }

  print "\e[0m\n";
  $row_idx++;
}

print "\e[0m";
  ' "${all_file}" "${use_ascii_mosaic}"
}

render_one_subpage() {
  local idx="$1"
  local header_file="${header_file_base}_${idx}.bin"
  local content_file="${content_file_base}_${idx}.bin"
  local cmd_file="${cmd_file_base}_${idx}.bin"
  local all_file="${all_file_base}_${idx}.bin"
  local subpage_number

  decode_subpage "${idx}"
  subpage_number="$(jq -r ".subpages[${idx}].subpageNumber" "${json_file}")"

  echo "Channel=${channel} Page=${page} SubpageIndex=${idx} SubpageNumber=${subpage_number}" >&2

  if [[ "${raw_mode}" -eq 1 ]]; then
    echo "Component sizes (bytes):" >&2
    wc -c "${header_file}" "${content_file}" "${cmd_file}" "${all_file}" >&2
    render_raw "${all_file}"
  else
    render_ansi "${all_file}" "${ascii_mosaic}"
  fi
}

if [[ -n "${subpage_index}" ]]; then
  validate_subpage_index "${subpage_index}"
  render_one_subpage "${subpage_index}"
elif [[ "${cycle_mode}" -eq 1 ]]; then
  while :; do
    for ((idx=0; idx<subpage_count; idx++)); do
      clear
      render_one_subpage "${idx}"
      sleep "${delay_seconds}"
    done
  done
else
  render_one_subpage 0
fi

if [[ "${raw_mode}" -eq 1 ]]; then
  echo "Tip: '.' in raw mode indicates non-printable/control bytes after parity strip." >&2
else
  if [[ "${ascii_mosaic}" -eq 1 ]]; then
    echo "Renderer mode: ANSI colors + ASCII mosaic approximation." >&2
  else
    echo "Renderer mode: ANSI colors + Unicode Braille mosaic approximation." >&2
  fi
fi
