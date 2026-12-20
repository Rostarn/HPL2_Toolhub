#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/hpl2_toolhub"
CONFIG_FILE="$CONFIG_DIR/gamedir"

# Locate binary (works both in an extracted release folder and a source checkout)
if [ -x "$SCRIPT_DIR/HPL2_Toolhub.bin.x86_64" ]; then
    BIN="$SCRIPT_DIR/HPL2_Toolhub.bin.x86_64"
elif [ -x "$SCRIPT_DIR/build/HPL2_Toolhub.bin.x86_64" ]; then
    BIN="$SCRIPT_DIR/build/HPL2_Toolhub.bin.x86_64"
else
    echo "Error: HPL2_Toolhub.bin.x86_64 not found."
    echo "If building from source, run: ./build.sh"
    exit 1
fi

# Parse optional --gamedir / -g flag before forwarding remaining args to the app
GAMEDIR_ARG=""
EXTRA_ARGS=()
while [ $# -gt 0 ]; do
    case "$1" in
        --gamedir|-g)
            if [ $# -lt 2 ]; then
                echo "Error: --gamedir requires a path argument."
                exit 1
            fi
            GAMEDIR_ARG="$2"
            shift 2
            ;;
        --gamedir=*)
            GAMEDIR_ARG="${1#*=}"
            shift
            ;;
        --install-shortcut)
            ICON_PATH="$SCRIPT_DIR/assets/icons/hpl2_toolhub_icon.png"
            APPS_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
            mkdir -p "$APPS_DIR"
            DESKTOP_CONTENT="[Desktop Entry]
Type=Application
Version=1.0
Name=HPL2 Toolhub
GenericName=Amnesia Studio Suite
Comment=Unified 7-Tab Studio Editor for Amnesia: The Dark Descent
Exec=\"$SCRIPT_DIR/run_toolhub.sh\"
Path=$SCRIPT_DIR
Icon=$ICON_PATH
Terminal=false
Categories=Development;Game;Graphics;3DGraphics;
StartupWMClass=HPL2_Toolhub.bin.x86_64
Keywords=Amnesia;HPL2;LevelEditor;ModelEditor;Modding;"
            printf '%s\n' "$DESKTOP_CONTENT" > "$APPS_DIR/HPL2_Toolhub.desktop"
            chmod +x "$APPS_DIR/HPL2_Toolhub.desktop"
            printf '%s\n' "$DESKTOP_CONTENT" > "$SCRIPT_DIR/HPL2_Toolhub.desktop"
            chmod +x "$SCRIPT_DIR/HPL2_Toolhub.desktop"
            if [ -d "$HOME/Desktop" ]; then
                printf '%s\n' "$DESKTOP_CONTENT" > "$HOME/Desktop/HPL2_Toolhub.desktop"
                chmod +x "$HOME/Desktop/HPL2_Toolhub.desktop"
                echo "Installed HPL2 Toolhub shortcut to App Menu and Desktop!"
            else
                echo "Installed HPL2 Toolhub shortcut to App Menu ($APPS_DIR/HPL2_Toolhub.desktop)!"
            fi
            exit 0
            ;;
        --help|-h)
            echo "HPL2 Toolhub Launcher"
            echo ""
            echo "Usage: ./run_toolhub.sh [options] [toolhub args]"
            echo ""
            echo "Options:"
            echo "  -g, --gamedir <path>   Path to Amnesia: The Dark Descent folder (saved for future runs)"
            echo "  --install-shortcut     Create Desktop & Application Menu launcher with the Toolhub icon"
            echo "  -h, --help             Show this help message"
            echo ""
            echo "You can also set AMNESIA_GAMEDIR=/path/to/amnesia in your environment."
            exit 0
            ;;
        *)
            EXTRA_ARGS+=("$1")
            shift
            ;;
    esac
done

resolve_gamedir() {
    local dir="$1"
    [ -z "$dir" ] && return 1
    if [ -f "$dir/resources.cfg" ]; then
        printf '%s' "$dir"
        return 0
    fi
    if [ -f "$dir/game/resources.cfg" ]; then
        printf '%s' "$dir/game"
        return 0
    fi
    return 1
}

GAMEDIR=""

# 1. Explicit --gamedir CLI argument (and remember it)
if [ -n "$GAMEDIR_ARG" ]; then
    if GAMEDIR="$(resolve_gamedir "$GAMEDIR_ARG")"; then
        mkdir -p "$CONFIG_DIR"
        printf '%s\n' "$GAMEDIR" > "$CONFIG_FILE"
    else
        echo "Error: Could not find resources.cfg inside: $GAMEDIR_ARG"
        exit 1
    fi
fi

# 2. AMNESIA_GAMEDIR environment variable
if [ -z "$GAMEDIR" ] && [ -n "${AMNESIA_GAMEDIR:-}" ]; then
    GAMEDIR="$(resolve_gamedir "$AMNESIA_GAMEDIR" || true)"
fi

# 3. Saved config (~/.config/hpl2_toolhub/gamedir)
if [ -z "$GAMEDIR" ] && [ -f "$CONFIG_FILE" ]; then
    SAVED_DIR="$(head -n 1 "$CONFIG_FILE" | tr -d '\r')"
    GAMEDIR="$(resolve_gamedir "$SAVED_DIR" || true)"
fi

# 4. Auto-detect common Linux install locations (Steam, Flatpak Steam, Heroic, GOG)
if [ -z "$GAMEDIR" ]; then
    CANDIDATES=(
        "$HOME/.local/share/Steam/steamapps/common/Amnesia The Dark Descent"
        "$HOME/.steam/steam/steamapps/common/Amnesia The Dark Descent"
        "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/common/Amnesia The Dark Descent"
        "$HOME/Games/Heroic/Amnesia - The Dark Descent"
        "$HOME/Games/Amnesia - The Dark Descent"
        "$HOME/GOG Games/Amnesia The Dark Descent"
        "$HOME/GOG Games/Amnesia - The Dark Descent"
        "/opt/amnesia"
    )
    for candidate in "${CANDIDATES[@]}"; do
        if GAMEDIR="$(resolve_gamedir "$candidate" || true)" && [ -n "$GAMEDIR" ]; then
            break
        fi
    done
fi

# 5. Interactive folder picker fallback (Zenity / KDialog) if running in a desktop session
if [ -z "$GAMEDIR" ] && [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    PICKED=""
    if command -v zenity >/dev/null 2>&1; then
        PICKED="$(zenity --file-selection --directory --title="Select your Amnesia: The Dark Descent folder" 2>/dev/null || true)"
    elif command -v kdialog >/dev/null 2>&1; then
        PICKED="$(kdialog --getexistingdirectory "$HOME" --title "Select your Amnesia: The Dark Descent folder" 2>/dev/null || true)"
    fi
    if [ -n "$PICKED" ]; then
        if GAMEDIR="$(resolve_gamedir "$PICKED" || true)" && [ -n "$GAMEDIR" ]; then
            mkdir -p "$CONFIG_DIR"
            printf '%s\n' "$GAMEDIR" > "$CONFIG_FILE"
        else
            echo "Error: Selected folder does not contain resources.cfg: $PICKED"
            exit 1
        fi
    fi
fi

if [ -z "$GAMEDIR" ] || [ ! -d "$GAMEDIR" ]; then
    echo "Error: Could not locate your Amnesia: The Dark Descent installation."
    echo ""
    echo "Please pass your game folder once (it will be remembered automatically):"
    echo "  ./run_toolhub.sh --gamedir \"/path/to/Amnesia - The Dark Descent\""
    echo ""
    echo "Or set AMNESIA_GAMEDIR=/path/to/amnesia and run again."
    exit 1
fi

if [ ! -d "$GAMEDIR/editor" ]; then
    echo "Note: '$GAMEDIR/editor' folder was not found."
    echo "The HPL2 editors require the 'editor/' resource folder from Amnesia (skins, icons, preview meshes)."
fi

cd "$GAMEDIR"
exec "$BIN" -cwd "${EXTRA_ARGS[@]}"
