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

if [[ $# -lt 2 || $# -gt 3 ]]; then
  echo "Usage: $0 <channel> <page> [subpage_index]" >&2
  echo "Example: $0 srf1 100 0" >&2
  exit 1
fi

channel="$1"
page="$2"
subpage_index="${3:-0}"

url="https://api.teletext.ch/channels/${channel}/pages/${page}"
json_file="/tmp/tt_${channel}_${page}.json"
header_file="/tmp/tt_${channel}_${page}_header.bin"
content_file="/tmp/tt_${channel}_${page}_content.bin"
cmd_file="/tmp/tt_${channel}_${page}_cmd.bin"
all_file="/tmp/tt_${channel}_${page}_all.bin"

echo "Fetching ${url} ..."
curl -fsS "${url}" -o "${json_file}"

jq -e ".subpages[${subpage_index}]" "${json_file}" >/dev/null

jq -r ".subpages[${subpage_index}].ep1Info.data.ep1Format.header" "${json_file}" | base64 -d > "${header_file}"
jq -r ".subpages[${subpage_index}].ep1Info.data.ep1Format.content" "${json_file}" | base64 -d > "${content_file}"
jq -r ".subpages[${subpage_index}].ep1Info.data.ep1Format.commandRow" "${json_file}" | base64 -d > "${cmd_file}"

cat "${header_file}" "${content_file}" "${cmd_file}" > "${all_file}"

echo
echo "Component sizes (bytes):"
wc -c "${header_file}" "${content_file}" "${cmd_file}" "${all_file}"

echo
echo "Rows (40 bytes each):"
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

echo
echo "Tip: '.' in the ASCII preview means non-printable/control teletext bytes."
