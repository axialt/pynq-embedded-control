#!/bin/sh
# Run one module's program on the board and save everything it prints.
#
#   docs/testing/scripts/run-on-board.sh <module> <test-name> [program arguments]
#       runs it now, output on your screen and in the log; stop with Ctrl+C
#   docs/testing/scripts/run-on-board.sh --background <module> <test-name> [program arguments] [< file]
#       starts it and returns at once; it keeps running when you unplug the cable
#   docs/testing/scripts/run-on-board.sh --fetch <module>
#       stops the program started with --background and copies its log
#
# Examples:
#   docs/testing/scripts/run-on-board.sh heartbeat H4-square-120
#   docs/testing/scripts/run-on-board.sh decision-making D1-figure4
#   docs/testing/scripts/run-on-board.sh communication D2-sender text
#   docs/testing/scripts/run-on-board.sh --background communication D5-sender text "<" d5-falling-bpm.txt
#   BOARD=student@10.43.0.1 docs/testing/scripts/run-on-board.sh crying C5-sweep
#
# <module> is heartbeat, crying, decision-making, motor-driver or communication (the sender board).
# The program must already be on the board: tools/to-board.sh <module> first.
# It first stops any program called main (killall main, or with sudo if the boot program runs as
# root: enter the board's sudo password when prompted), then runs ./main in ~/libpynq-5EWC0-2023-v0.2.6/applications/<module>/.
# The log is copied to docs/testing/results/logs/YYYY-MM-DD-<module>-<test-name>.txt
# (heartbeat: also its rr.csv, as ...-<test-name>-rr.csv). It also stays on the board in ~/test-logs/.
# shellcheck disable=SC2029  # $d, $m, $name and the arguments are meant to expand before ssh sends them
set -e
cd "$(dirname "$0")/../../.."
mode=run
case $1 in
    --background) mode=background; shift ;;
    --fetch) mode=fetch; shift ;;
esac
m=$1
t=$2
b=${BOARD:-student@10.43.0.1}
d=libpynq-5EWC0-2023-v0.2.6/applications/$m
out=docs/testing/results/logs
if [ -z "$m" ] || { [ $mode != fetch ] && [ -z "$t" ]; }; then
    echo "usage: $0 [--background] <module> <test-name> [arguments]"
    echo "       $0 --fetch <module>"
    echo "modules: heartbeat crying decision-making motor-driver communication"
    exit 1
fi
mkdir -p "$out"

fetch() {    # copy ~/test-logs/$1.txt (and the heartbeat's rr.csv) from the board
    scp -q "$b:test-logs/$1.txt" "$out/$1.txt" || { echo "could not copy the log back"; exit 1; }
    if [ "$m" = heartbeat ]; then
        scp -q "$b:$d/rr.csv" "$out/$1-rr.csv" 2>/dev/null && echo "saved $out/$1-rr.csv"
    fi
    echo "saved $out/$1.txt ($(wc -l < "$out/$1.txt") lines)"
    case $m in
        heartbeat) echo "check: python3 docs/testing/scripts/check_log.py heartbeat $out/$1.txt --set-bpm <the setup's BPM>" ;;
        crying) echo "check: python3 docs/testing/scripts/check_log.py crying $out/$1.txt --set-pct <the baby screen's %>" ;;
        motor-driver) echo "check: python3 docs/testing/scripts/check_log.py motor $out/$1.txt" ;;
        decision-making) echo "check: python3 docs/testing/scripts/check_log.py decision $out/$1.txt" ;;
    esac
}

if [ $mode = fetch ]; then
    # the name of the log was written next to it when the program was started
    name=$(ssh "$b" "cat ~/test-logs/.background-$m") || { echo "nothing started with --background for $m on this board"; exit 1; }
    # SIGINT, like Ctrl+C, so the program stops cleanly and sets its outputs to 0
    ssh -t "$b" "killall -INT main 2>/dev/null || sudo -p 'board password: ' killall -INT main 2>/dev/null; sleep 2; rm -f ~/test-logs/.background-$m"
    fetch "$name"
    exit 0
fi

shift 2
name=$(date +%Y-%m-%d)-$m-$t
# never overwrite an earlier log of the same test: add -2, -3, ...
n=2
base=$name
while [ -e "$out/$name.txt" ]; do
    name=$base-$n
    n=$((n + 1))
done
start="killall main 2>/dev/null || sudo -p 'board password: ' killall main 2>/dev/null; sleep 1; mkdir -p ~/test-logs && cd $d &&
    { test -x ./main || { echo 'no ./main in $d: run tools/to-board.sh $m first'; exit 1; }; }"

if [ $mode = background ]; then
    # nohup and setsid: the program keeps running when ssh ends or the cable is unplugged.
    # Without "< file" in the arguments it reads nothing (a "< file" after </dev/null wins).
    # The braces put only ./main in the background: a "&" after the whole && chain would keep a
    # shell holding ssh's output open, and ssh would never return.
    ssh -t "$b" "$start && echo $name > ~/test-logs/.background-$m &&
        { setsid nohup ./main < /dev/null $* > ~/test-logs/$name.txt 2>&1 & } ; sleep 2; tail -n 5 ~/test-logs/$name.txt"
    echo
    echo "running in the background on the board, log ~/test-logs/$name.txt"
    echo "you can unplug the cable now. Afterwards: $0 --fetch $m"
    exit 0
fi

echo "board $b, program $d/main $*"
echo "log: $out/$name.txt   (stop with Ctrl+C)"
# -t: Ctrl+C reaches the program on the board. tee -i keeps writing after Ctrl+C, so the
# program's last lines ("stopped cleanly") are saved too.
ssh -t "$b" "$start && ./main $* 2>&1 | tee -i ~/test-logs/$name.txt" || true
fetch "$name"
