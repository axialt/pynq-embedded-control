#!/bin/sh
# Runs every test on a normal computer (no PYNQ needed). Takes about 30 seconds.
#   sh tests/run_tests.sh
set -u
cd "$(dirname "$0")/.." || exit 1
CF="-std=c11 -Wall -Wextra -pedantic -Werror"
SIM="-Itests/sim/include -Ifirmware"
T=$(mktemp -d)
FAILED=0
step() { echo; echo "=== $1"; }
fail() { echo "FAILED: $1"; FAILED=1; }

step "1. unit tests: loudness logic"
gcc $CF -Ifirmware tests/test_loudness.c firmware/loudness.c -lm -o $T/t_ld || fail "loudness test build"
$T/t_ld > $T/t_ld.out || fail "loudness tests"; grep -v "^ok" $T/t_ld.out
step "1b. the same loudness tests against the one-file version (simple/main.c)"
gcc -std=gnu11 -Wall -Wextra -pedantic -Werror -DSIMPLE -Itests/sim/include tests/test_loudness.c tests/sim/sim_board.c -lm -o $T/t_ld_simple || fail "simple loudness test build"
$T/t_ld_simple > $T/t_ld_simple.out || fail "simple loudness tests"; grep -v "^ok" $T/t_ld_simple.out
echo "$(grep -c '^ok' $T/t_ld.out) checks ok in firmware/, $(grep -c '^ok' $T/t_ld_simple.out) in simple/ (the rest only test the removed config checks)"
step "2. unit tests: UART message format and receiver"
gcc $CF -Ifirmware tests/test_link.c firmware/volume_link.c -lm -o $T/t_link || fail "link test build"
$T/t_link > $T/t_link.out || fail "link tests"; grep -v "^ok" $T/t_link.out

step "3. build the real programs against the PC stand-in for libpynq (-Werror)"
gcc $CF $SIM firmware/main.c firmware/loudness.c firmware/volume_link.c firmware/ui.c tests/sim/sim_board.c -lm -o $T/sender || fail "sender build"
gcc $CF $SIM examples/receiver_test/main.c firmware/volume_link.c tests/sim/sim_board.c -lm -o $T/receiver || fail "receiver build"
gcc -std=gnu11 -Wall -Wextra -pedantic -Werror $SIM simple/main.c tests/sim/sim_board.c -lm -o $T/simple 2>&1 | head -20; [ -x $T/simple ] || fail "simple build"
[ $FAILED -eq 0 ] || { echo "build failed, stopping"; exit 1; }
echo "built"

echo "dummy font" > $T/font.FNT
step "4. simulated board (about 15 s): scripted baby, display on, spike, unplugged mic"
( cd $T
  RYB_FONT=$T/font.FNT SIM_UART_OUT=$T/a_uart.txt SIM_UI_LOG=$T/a_ui.txt timeout -s INT --preserve-status 14 $T/sender > $T/a_out.txt 2> $T/a_err.txt; echo $? > $T/a_code ) &
( cd $T
  SIM_UART_OUT=$T/b_uart.txt SIM_UI_LOG=$T/b_ui.txt RYB_FONT=/nonexistent timeout -s INT --preserve-status 9 $T/sender > $T/b_out.txt 2> $T/b_err.txt; echo $? > $T/b_code ) &
( cd $T
  RYB_FONT=$T/font.FNT SIM_SCENARIO=saturated SIM_UART_OUT=$T/d_uart.txt SIM_UI_LOG=$T/d_ui.txt timeout -s INT --preserve-status 9 $T/sender > $T/d_out.txt 2> $T/d_err.txt; echo $? > $T/d_code ) &
( cd $T
  RYB_FONT=$T/font.FNT SIM_UART_OUT=$T/e_uart.txt SIM_UI_LOG=$T/e_ui.txt timeout -s INT --preserve-status 14 $T/simple > $T/e_out.txt 2> $T/e_err.txt; echo $? > $T/e_code ) &
# The simulated boards run on the real clock, so many at once make each other late on a busy
# machine. Run A, B and D first (3 at a time), then the six spike runs.
wait
for at in 4.000 4.009 4.017 4.026 4.034 4.043; do
  ( cd $T
    SIM_SCENARIO=spike SIM_SPIKE_AT=$at SIM_UART_OUT=$T/s_$at.txt SIM_UI_LOG=$T/s_ui_$at.txt timeout -s INT --preserve-status 7 $T/sender -n > $T/s_$at.out 2>&1 ) &
done
wait

echo "-- run A (display on, 14 s): program exit code $(cat $T/a_code), stderr: [$(cat $T/a_err.txt)]"
[ "$(cat $T/a_code)" = "0" ] || fail "run A did not exit cleanly (a display error would show here)"
grep -q "stopped cleanly" $T/a_out.txt || fail "run A: no clean shutdown"
python3 tests/sim/analyze_sender.py $T/a_uart.txt $T/a_ui.txt || fail "run A checks"

echo "-- run E: the one-file version (simple/main.c), same scenario as run A, program exit code $(cat $T/e_code)"
[ "$(cat $T/e_code)" = "0" ] && grep -q "stopped cleanly" $T/e_out.txt || fail "run E (simple) did not stop cleanly"
python3 tests/sim/analyze_sender.py $T/e_uart.txt $T/e_ui.txt || fail "run E checks"
cmp -s $T/a_uart.txt $T/e_uart.txt && echo "same bytes as run A" || echo "(bytes differ from run A in timing only: the simulated board runs on the real clock)"

step "5. receiver test: feed run A's bytes to the receiver, as the decision module would see them"
# Only the first 12.5 s are replayed, so the receiver (stopped at 14 s) still has 1.5 s to spare
# on a slow machine. After the replay ends there is silence: that is a second stale period.
awk '$1 <= 12.5' $T/a_uart.txt > $T/a_replay.txt
( cd $T; SIM_UART_IN=$T/a_replay.txt SIM_UART_OUT=$T/r_uart.txt SIM_UI_LOG=$T/r_ui.txt timeout -s INT --preserve-status 14 $T/receiver > $T/r_out.txt 2>&1 )
tail -1 $T/r_out.txt
SENT=$(python3 - <<PY
print(sum(1 for l in open("$T/a_replay.txt") if l.split()[1] == "10"))
PY
)
echo "$(tail -1 $T/r_out.txt)" | grep -q "valid=$SENT bad_lines=0 stale_episodes=2" && echo "PASS  receiver accepted all $SENT messages, 0 rejected, 2 stale periods (the unplugged microphone, and the end of the replay)" || fail "receiver result differs from the $SENT messages sent"

step "6. spike sweep: a 100 ms spike at six different timings, baseline must stay 0.55 V"
for at in 4.000 4.009 4.017 4.026 4.034 4.043; do
  B=$(grep -o 'baseline=[0-9.]*' $T/s_$at.out | sed 's/baseline=//' | sort -n | tail -1)
  python3 -c "import sys; sys.exit(0 if abs(float('$B')-0.55) < 0.005 else 1)" && echo "PASS  spike at $at s: baseline $B V" || fail "spike at $at s moved the baseline to $B"
done

step "7. no display font: the sound module must keep sending"
grep -q "running without display" $T/b_out.txt && echo "PASS  prints that it runs without display" || fail "no fallback message"
[ "$(cat $T/b_code)" = "0" ] && [ -s $T/b_uart.txt ] && echo "PASS  exit code 0 and $(wc -l < $T/b_uart.txt) bytes were still sent" || fail "module stopped without a font"

step "8. ADC saturated (front end drives the input to its limit)"
grep -q "SATURATED" $T/d_out.txt && echo "PASS  status line warns: SATURATED" || fail "no saturation warning"
grep -q "ADC FULL" $T/d_ui.txt && echo "PASS  display shows ADC FULL" || fail "no saturation text on display"

rm -rf $T
echo
[ $FAILED -eq 0 ] && echo "ALL TESTS PASSED" || { echo "SOME TESTS FAILED"; exit 1; }
