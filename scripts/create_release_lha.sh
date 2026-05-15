#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT_DIR=$(CDPATH= cd -- "${SCRIPT_DIR}/.." && pwd)

APP_NAME="AmiTeletext"
LHA_CMD=${LHA_CMD:-}
STAGE_ONLY=0

usage() {
  cat <<'EOF'
Usage: scripts/create_release_lha.sh [--stage-only] [release-name]

Creates a distribution-ready AmiTeletext release tree and, if possible, an
LHA archive under tmp/releases/.

Options:
  --stage-only   Build the staged release tree only, skip LHA creation.
  -h, --help     Show this help.

Arguments:
  release-name   Optional archive base name. Defaults to
                 AmiTeletext-YYYYMMDD-g<gitsha>.

Environment:
  LHA_CMD        Override the LHA archiver command to use. If unset, the script
                 prefers a create-capable archiver such as jlha and falls back
                 to lha only when it can really write archives.
EOF
}

die() {
  echo "ERROR: $*" >&2
  exit 1
}

note() {
  echo "$*"
}

default_release_name() {
  local git_id
  if git -C "$ROOT_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    git_id=$(git -C "$ROOT_DIR" rev-parse --short HEAD)
    printf '%s-%s-g%s\n' "$APP_NAME" "$(date +%Y%m%d)" "$git_id"
  else
    printf '%s-%s\n' "$APP_NAME" "$(date +%Y%m%d)"
  fi
}

require_file() {
  local path=$1
  local hint=$2
  [[ -f "$path" ]] || die "Missing required file: ${path#$ROOT_DIR/}. ${hint}"
}

require_dir() {
  local path=$1
  local hint=$2
  [[ -d "$path" ]] || die "Missing required directory: ${path#$ROOT_DIR/}. ${hint}"
}

lha_can_create() {
  local cmd=$1
  local probe_root probe_archive probe_file output

  command -v "$cmd" >/dev/null 2>&1 || return 1

  mkdir -p "$ROOT_DIR/tmp"
  probe_root=$(mktemp -d "$ROOT_DIR/tmp/lha-probe.XXXXXX")
  trap 'rm -rf "$probe_root"' RETURN

  probe_archive="$probe_root/probe.lha"
  probe_file="$probe_root/probe.txt"
  printf 'probe\n' > "$probe_file"

  output=$("$cmd" a "$probe_archive" "$probe_file" 2>&1 || true)
  if [[ -f "$probe_archive" ]]; then
    rm -rf "$probe_root"
    trap - RETURN
    return 0
  fi

  rm -rf "$probe_root"
  trap - RETURN
  [[ "$output" == *"usage:"* ]] && return 1
  return 1
}

select_lha_cmd() {
  if [[ -n "$LHA_CMD" ]]; then
    echo "$LHA_CMD"
    return 0
  fi

  if lha_can_create jlha; then
    echo jlha
    return 0
  fi

  if lha_can_create lha; then
    echo lha
    return 0
  fi

  echo lha
}

copy_tree() {
  local src=$1
  local dest=$2
  mkdir -p "$dest"
  cp -a "$src"/. "$dest"/
}

release_name=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --stage-only)
      STAGE_ONLY=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    --)
      shift
      break
      ;;
    -*)
      die "Unknown option: $1"
      ;;
    *)
      if [[ -n "$release_name" ]]; then
        die "Only one release name may be specified."
      fi
      release_name=$1
      shift
      ;;
  esac
done

if [[ $# -gt 0 ]]; then
  die "Unexpected argument: $1"
fi

if [[ -z "$release_name" ]]; then
  release_name=$(default_release_name)
fi

LHA_CMD=$(select_lha_cmd)

stage_root="$ROOT_DIR/tmp/release-stage/$release_name"
archive_root="$ROOT_DIR/tmp/releases"
archive_path="$archive_root/$release_name.lha"

require_file "$ROOT_DIR/AmiTeletext" "Build it first with 'make'."
require_file "$ROOT_DIR/AmiTeletext.info" "Create or import the application icon before packaging."
require_file "$ROOT_DIR/Install-utf8" "Install-utf8 source is required."
# Generate ISO-8859-1 Install from UTF-8 source if not already present
if [[ ! -f "$ROOT_DIR/Install" ]]; then
  note "Generating Install (ISO-8859-1) from Install-utf8..."
  iconv -c -f UTF-8 -t ISO8859-1 "$ROOT_DIR/Install-utf8" > "$ROOT_DIR/Install"
fi
require_file "$ROOT_DIR/README.md" "Repository documentation must be present in the release payload."
require_file "$ROOT_DIR/INSTALLER.md" "Installer usage notes must be present in the release payload."
require_file "$ROOT_DIR/README_AMIGA_APP.md" "Amiga app compatibility notes must be present in the release payload."
require_file "$ROOT_DIR/LICENSE" "The release archive must contain the project license."
require_file "$ROOT_DIR/MakeIcons.sh" "The Amiga-side icon helper is part of the release payload."
require_file "$ROOT_DIR/channels_live.json" "The live channels fixture is required by the application."

require_dir "$ROOT_DIR/pages" "Generate or restore the page fixtures before packaging."
require_file "$ROOT_DIR/pages/welcome_100.json" "Run 'make welcome-pages' if the welcome fixtures are missing."
require_file "$ROOT_DIR/pages/welcome_fr_100.json" "Run 'make welcome-pages' if the welcome fixtures are missing."
require_file "$ROOT_DIR/pages/welcome_de_100.json" "Run 'make welcome-pages' if the welcome fixtures are missing."
require_file "$ROOT_DIR/pages/welcome_it_100.json" "Run 'make welcome-pages' if the welcome fixtures are missing."

require_file "$ROOT_DIR/locale/build/francais/AmiTeletext.catalog" "Run 'make catalogs' or 'make catalogs-vamos' before packaging."
require_file "$ROOT_DIR/locale/build/deutsch/AmiTeletext.catalog" "Run 'make catalogs' or 'make catalogs-vamos' before packaging."
require_file "$ROOT_DIR/locale/build/italiano/AmiTeletext.catalog" "Run 'make catalogs' or 'make catalogs-vamos' before packaging."

rm -rf "$stage_root"
mkdir -p "$stage_root"
mkdir -p "$archive_root"

note "Staging release tree in ${stage_root#$ROOT_DIR/}"

cp -a "$ROOT_DIR/AmiTeletext" "$stage_root/"
cp -a "$ROOT_DIR/AmiTeletext.info" "$stage_root/"
cp -a "$ROOT_DIR/Install" "$stage_root/"
cp -a "$ROOT_DIR/README.md" "$stage_root/"
cp -a "$ROOT_DIR/INSTALLER.md" "$stage_root/"
cp -a "$ROOT_DIR/README_AMIGA_APP.md" "$stage_root/"
cp -a "$ROOT_DIR/LICENSE" "$stage_root/"
cp -a "$ROOT_DIR/MakeIcons.sh" "$stage_root/"
cp -a "$ROOT_DIR/channels_live.json" "$stage_root/"

if [[ -f "$ROOT_DIR/Install.info" ]]; then
  cp -a "$ROOT_DIR/Install.info" "$stage_root/"
else
  note "WARNING: Install.info not found; the archive will include the Install script only."
fi

copy_tree "$ROOT_DIR/pages" "$stage_root/pages"

mkdir -p "$stage_root/locale/build/francais"
mkdir -p "$stage_root/locale/build/deutsch"
mkdir -p "$stage_root/locale/build/italiano"
cp -a "$ROOT_DIR/locale/build/francais/AmiTeletext.catalog" "$stage_root/locale/build/francais/"
cp -a "$ROOT_DIR/locale/build/deutsch/AmiTeletext.catalog" "$stage_root/locale/build/deutsch/"
cp -a "$ROOT_DIR/locale/build/italiano/AmiTeletext.catalog" "$stage_root/locale/build/italiano/"

if [[ "$STAGE_ONLY" -eq 1 ]]; then
  note "Stage-only mode enabled; archive creation skipped."
  note "Staged release tree: ${stage_root#$ROOT_DIR/}"
  exit 0
fi

lha_can_create "$LHA_CMD" || die "'${LHA_CMD}' cannot create LHA archives on this host. Install a create-capable LHA tool and retry, or run with --stage-only."

rm -f "$archive_path"
(
  cd "$ROOT_DIR/tmp/release-stage"
  "$LHA_CMD" a "$archive_path" "$release_name"
)

note "Created release archive: ${archive_path#$ROOT_DIR/}"