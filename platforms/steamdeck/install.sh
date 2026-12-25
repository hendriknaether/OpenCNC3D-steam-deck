#!/bin/bash
# Install OpenCNC3D on a Steam Deck, or bring an install up to date.
#
#   ./install.sh [--no-steam] [FOLDER]        FOLDER: ~/Games/OpenCNC3D unless you name one
#
# Needs no password and changes nothing of the system. It copies the programs to FOLDER, has
# the launcher download the game data (2.1 GB, from opencnc3d.com, checked against its
# published checksum), adds the controller layout to Steam's templates, and adds the game to
# Steam and to the desktop's menu. Run again it leaves settings, saves and data as they are.
set -e
here=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
dest="$HOME/Games/OpenCNC3D"
steam=1
for a in "$@"; do
    case "$a" in
    --no-steam) steam=0 ;;
    -h|--help) sed -n '2,9p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*) echo "unknown option: $a" >&2; exit 1 ;;
    *) dest="$a" ;;
    esac
done

finish() {
    r=$?
    [ $r -eq 0 ] || printf '\nThe installation did not finish. Nothing is lost: run it again to carry on.\n'
    [ -z "$OPENCNC3D_WAIT" ] || read -r -p "Press Enter to close this window. " _ || true
}
trap finish EXIT
stop() { echo "$*" >&2; exit 1; }

[ "$(id -u)" != 0 ] || stop "Run this without sudo."
[ -f "$here/programs/opencnc3d" ] || stop "The folder 'programs' is missing. Unpack the whole download first."
for p in opencnc3d opencnc3d-launcher cnc_eyes; do
    ! pgrep -x "${p:0:15}" >/dev/null || stop "OpenCNC3D is running. Close it and run this again."
done
mkdir -p "$dest"
dest=$(cd "$dest" && pwd)
version=$(tr -d '[:space:]' < "$here/programs/data-version")
has_data() { grep -qx "version $version" "$dest/opencnc3d-module-td.txt" 2>/dev/null; }

echo "Installing to $dest"
if ! has_data; then
    free=$(df -Pk "$dest" | awk 'NR==2 { print $4 }')
    [ "$free" -gt 7000000 ] || stop "Not enough room: the game needs 7 GB free while it installs."
fi

echo "1/4  Programs"
for f in "$here"/programs/*; do
    n=$(basename "$f")
    case "$n" in *.vdf|data-version) continue ;; esac
    # Beside the old one first, then over it, so a broken copy never replaces a good one.
    cp "$f" "$dest/$n.new"
    mv -f "$dest/$n.new" "$dest/$n"
done
mkdir -p "$dest/licences"
cp "$here"/licences/* "$here/SOURCE.txt" "$dest/licences/"
cat > "$dest/start.sh" <<'END'
#!/bin/sh
cd "$(dirname "$(readlink -f "$0")")" && exec ./opencnc3d "$@"
END
chmod 755 "$dest/start.sh"

echo "2/4  Game data"
if has_data; then
    echo "     already there"
else
    echo "     downloading 2.1 GB, this can take a while"
    keep_awake=
    ! command -v systemd-inhibit >/dev/null || keep_awake="systemd-inhibit --what=idle:sleep --who=OpenCNC3D --why=Downloading"
    log=$(mktemp)
    # The launcher prints MODULE|progress|state=...|pct=...|... once a second.
    (cd "$dest" && $keep_awake ./opencnc3d-launcher --install-module td --dir "$dest" 2>&1) | tee "$log" |
        awk -F'|' '$2 == "progress" { sub(/.*=/, "", $4); printf "\r     %3d %%", $4; fflush() } END { print "" }'
    if ! has_data; then
        grep '^MODULE-INSTALL' "$log" | cut -d'|' -f3 >&2 || true
        rm -f "$log"
        stop "The game data could not be installed."
    fi
    rm -f "$log"
fi

echo "3/4  Controller layout"
steamdir="$HOME/.local/share/Steam"
if [ -d "$steamdir" ]; then
    mkdir -p "$steamdir/controller_base/templates"
    cp "$here/programs/controller_neptune_opencnc3d.vdf" "$steamdir/controller_base/templates/"
else
    echo "     no Steam here, skipped"
fi

echo "4/4  Menu entries"
apps="$HOME/.local/share/applications"
mkdir -p "$apps"
entry() { # file, name, comment, program
    cat > "$apps/$1" <<END
[Desktop Entry]
Type=Application
Name=$2
Comment=$3
Exec="$dest/$4"
Path=$dest
Icon=$dest/opencnc3d.svg
Categories=Game;
Terminal=false
END
    chmod 755 "$apps/$1"
}
entry opencnc3d.desktop OpenCNC3D "Command & Conquer in 3D" start.sh
entry opencnc3d-launcher.desktop "OpenCNC3D Launcher" "Music, movies and game data" opencnc3d-launcher
if [ $steam -eq 1 ]; then
    if grep -aqsF "$dest/start.sh" "$steamdir"/userdata/*/config/shortcuts.vdf; then
        echo "     already in Steam"
    elif command -v steamos-add-to-steam >/dev/null && steamos-add-to-steam "$apps/opencnc3d.desktop" >/dev/null 2>&1; then
        echo "     added to Steam"
    else
        echo "     could not add it to Steam. In Steam: Games, Add a Non-Steam Game, OpenCNC3D."
    fi
fi

cat <<END

Done. Two things are left:

  1. Restart Steam (or the Deck), so that it sees the controller layout.
  2. In Gaming Mode open OpenCNC3D, the controller button, the layout's name, Templates,
     and choose the OpenCNC3D layout.

You can delete the downloaded folder now.
END
