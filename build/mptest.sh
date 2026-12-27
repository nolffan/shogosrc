#!/usr/bin/env bash
# The multiplayer test of the modern build (docs/MODERN.md, M-18): a local
# master server, the dedicated server and a client, all in the build
# container, with no traffic to the Internet.
#
#   build/mptest.sh [gamedir]       (in the build container; `make mptest`
#                                    runs it)
#
# gamedir   a modern game directory (default out/shogo-modern-release)
#
# The server's game port is $MPTEST_PORT (default 27999), not the default
# port 27888: the join dialog's broadcast (`*`) asks port 27888 only, so a
# server in the dialog's list comes from the master's list.
#
# The steps:
#  1. build/gamespy.py stub: a GameSpy master on 127.0.0.1 (UDP 27900, TCP
#     28900). It logs each packet that it gets (stub.log).
#  2. ShogoSrv.exe -GO -CONFIG mptest.cfg -MasterServer 127.0.0.1, under
#     its own Xvfb and in its own Wine prefix (out/play/prefix-server), in
#     out/play/<name>-server/ (set up as build/playtest.sh sets up a run).
#     UseGameSpy is on. The test waits for the heartbeat in stub.log.
#  3. build/gamespy.py: the master's list (as the game's join dialog asks
#     for it), and \status\ to the game port and to the query port.
#  4. build/playtest.sh with +Connect 127.0.0.1:<port> (the retail direct
#     join): the client takes the defaults of the player set-up dialog
#     (OK) and joins the server's level; the script build/mptest.txt takes
#     the shots. Meanwhile the test asks the server \status\ each 5 s: the
#     client ("mptester") must come into its player list.
#  5. build/playtest.sh with +Multiplayer 1: the multiplayer wizard of the
#     game (build/mptest-list.txt): TCP/IP, the player, then the TCP/IP
#     join dialog, which gets the server from the master (MasterServer
#     127.0.0.1). Next joins the first server of the list. The client
#     ("mplister") must come into the server's player list.
#  6. The server stops (Escape, then Yes, through xdotool). The master
#     must get \statechanged\2, and the server must not crash.
#
# Written in out/play/<name>-server/: stub.log, server.log (wine),
# queries.txt (the answers of step 3 and 4), shot.png (the server's
# window), result.txt (PASS or FAIL, and why). The clients' runs are
# out/play/<name>-client/ and out/play/<name>-list/ (build/playtest.sh). The exit status is 0 only
# for PASS.
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
for t in wine xvfb-run xdotool import python3; do
    command -v $t >/dev/null 2>&1 || { echo "mptest.sh: no $t here -- run it in the build container (make mptest / make shell)"; exit 2; }
done
GAMEDIR="${1:-out/shogo-modern-release}"
PORT="${MPTEST_PORT:-27999}"
QPORT=$((PORT + 149))
abs() { case "$1" in /*) echo "$1" ;; *) echo "$REPO/$1" ;; esac; }
GAME="$(abs "$GAMEDIR")"
EXE=ShogoSrv.exe
[ -f "$GAME/$EXE" ] || { echo "$GAME/$EXE missing -- not a game directory (build/all.sh makes one)"; exit 2; }
NAME="${MPTEST_NAME:-mptest}"
RUN="$REPO/out/play/$NAME-server"
rm -rf "$RUN"; mkdir -p "$RUN"

REL="$(python3 -c 'import os,sys; print(os.path.relpath(sys.argv[1], sys.argv[2]))' "$GAME" "$RUN")"
for f in "$GAME"/*; do
    b=$(basename "$f")
    case "$b" in custom|Custom|Save|autoexec.cfg|ShogoSrv.cfg|shogosrv.cfg) continue ;; esac
    if [ -f "$f" ] && { [ "$(head -c 2 "$f" | tr -d '\0')" = MZ ] || [ "$(stat -c %s "$f")" -lt 1048576 ]; }; then
        cp "$f" "$RUN/$b"
    else
        ln -s "$REL/$b" "$RUN/$b"
    fi
done
mkdir -p "$RUN/Custom"
# The configuration (NetStart.cpp, "Key" "Value"): TCP/IP, deathmatch, a
# frag limit of 25, the GameSpy heartbeat on, no web site registration.
LEVEL="${MPTEST_LEVEL:-Worlds\\Multi\\MCA_Spires}"
printf '"%s" "%s"\r\n' ServerName mptest ServiceName "Internet TCP/IP" \
    NetService 0 GameType 1 EndType 1 EndFrags 25 MaxPlayers 8 Port "$PORT" \
    UseGameSpy 1 ServerReg 0 UpdateInfo 1 DashGoInfo 1 \
    Level0 "$LEVEL" NumLevels 1 > "$RUN/mptest.cfg"

GS="python3 -I $REPO/build/gamespy.py"
cd "$RUN"
fail() { echo "FAIL: $*" > result.txt; }

# 1. the local master
$GS stub --seconds 900 > stub.log 2>&1 &
STUB=$!
sleep 1

# 2. the server, in its own prefix and on its own display
export WINEDEBUG="${MPTEST_WINEDEBUG:--all,+seh}"
export WINEDLLOVERRIDES="mscoree,mshtml=;winedbg.exe=d"
SPREFIX="$REPO/out/play/prefix-server"
if [ ! -d "$SPREFIX" ]; then
    WINEPREFIX="$SPREFIX" wineboot -i >/dev/null 2>&1; WINEPREFIX="$SPREFIX" wineserver -w
fi
cat > server-runner.sh <<'RUNNER'
#!/bin/bash
wine ShogoSrv.exe -GO -CONFIG mptest.cfg -MasterServer 127.0.0.1 > server.log 2>&1 &
PID=$!
echo "$DISPLAY" > display.txt
while kill -0 $PID 2>/dev/null && [ ! -f stop.txt ]; do sleep 1; done
import -window root shot.png 2>/dev/null
xdotool search --onlyvisible --name '.' getwindowname %@ > windows.txt 2>/dev/null
# Escape in the server's dialog ("Shogo Server v2.2": OnCancel), then Yes
# (the default button) in its "exit?" box: StopServer, Term (statechanged 2)
W=$(xdotool search --onlyvisible --name 'Shogo Server' 2>/dev/null | head -1)
if [ -n "$W" ]; then
    xdotool windowactivate "$W" 2>/dev/null; xdotool windowfocus "$W" 2>/dev/null
    xdotool key Escape
    sleep 2
    xdotool search --onlyvisible --name '.' getwindowname %@ > windows-confirm.txt 2>/dev/null
    import -window root shot-confirm.png 2>/dev/null
    xdotool key Return
fi
for _ in $(seq 15); do kill -0 $PID 2>/dev/null || break; sleep 1; done
xdotool search --onlyvisible --name '.' getwindowname %@ > windows-end.txt 2>/dev/null
wineserver -k 2>/dev/null
RUNNER
WINEPREFIX="$SPREFIX" xvfb-run -a -s "-screen 0 800x600x24" bash server-runner.sh &
SRV=$!

ok=""
for _ in $(seq 90); do
    grep -q 'heartbeat' stub.log && grep -q 'validate from .* OK' stub.log && { ok=1; break; }
    sleep 1
done
{
    echo "== the master's list (game shogo, key checked)"
    $GS list 127.0.0.1 shogo 2>&1
    echo "== \\status\\ to the game port $PORT"
    $GS status 127.0.0.1:$PORT 2>&1
    echo "== \\status\\ to the query port $QPORT"
    $GS status 127.0.0.1:$QPORT 2>&1
} > queries.txt

# A client (build/playtest.sh): $1 its run's name, $2 its player name, $3
# its script, $4 more arguments. Meanwhile, ask the server \status\ each
# 5 s; the first answer that has the player is kept in queries.txt.
client() {
    PLAYTEST_NAME="$NAME-$1" PLAYTEST_SCRIPT="$REPO/build/$3" \
        PLAYTEST_ARGS="+NetPlayerName $2 +MasterServer 127.0.0.1 $4 ${MPTEST_CLIENT_ARGS:-}" \
        bash "$REPO/build/playtest.sh" "$GAME" - 0 > "client-$1.txt" 2>&1 &
    local cli=$! seen="" a=""
    while kill -0 $cli 2>/dev/null; do
        sleep 5
        [ -n "$seen" ] && continue
        a="$($GS status 127.0.0.1:$PORT 2>&1)"
        case "$a" in *"\\$2\\"*) seen=1 ;; esac
    done
    { echo "== \\status\\ while $2 plays"; echo "$a"; } >> queries.txt
    wait $cli
}

if [ -n "$ok" ]; then
    # 4. the direct join
    client client mptester mptest.txt "+Connect 127.0.0.1:$PORT"
    # 5. the join dialog with the master's list
    client list mplister mptest-list.txt "+Multiplayer 1"
fi

# 5. stop the server
touch stop.txt
wait $SRV 2>/dev/null
sleep 2
kill $STUB 2>/dev/null; wait $STUB 2>/dev/null

CLIENT_RESULT="$(cat "$REPO/out/play/$NAME-client/result.txt" 2>/dev/null)"
LIST_RESULT="$(cat "$REPO/out/play/$NAME-list/result.txt" 2>/dev/null)"
if [ -z "$ok" ]; then
    fail "no valid heartbeat at the local master in 90 s"
elif ! grep -q "127.0.0.1:$PORT" queries.txt; then
    fail "the master does not list the server"
elif [ "$(grep -c 'gamename\\shogo' queries.txt)" -lt 2 ]; then
    fail "no \\status\\ answer from the game port and the query port"
elif [ "${CLIENT_RESULT%%:*}" != ALIVE ]; then
    fail "the client (direct join): $CLIENT_RESULT"
elif ! grep -q 'player_[0-9]*\\mptester\\' queries.txt; then
    fail "the client (direct join) is not in the server's player list"
elif [ "${LIST_RESULT%%:*}" != ALIVE ]; then
    fail "the client (join dialog): $LIST_RESULT"
elif ! grep -q 'player_[0-9]*\\mplister\\' queries.txt; then
    fail "the client (join dialog) is not in the server's player list"
elif ! grep -q 'statechanged' stub.log; then
    fail "no statechanged at the master when the server stopped"
elif grep -q 'Unhandled' server.log; then
    fail "the server crashed: $(grep -m1 'Unhandled' server.log)"
else
    echo "PASS" > result.txt
fi
echo "-- stub.log:"; cat stub.log
echo "-- queries.txt:"; cat queries.txt
echo "-- client (direct join): $CLIENT_RESULT"
echo "-- client (join dialog): $LIST_RESULT"
cat result.txt
grep -q '^PASS' result.txt
