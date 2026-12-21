#!/bin/sh
# Copy one module's firmware/ to the board and build it there.
#   tools/to-board.sh crying
#   BOARD=student@10.43.0.1 tools/to-board.sh decision-making
#   SRC=simple tools/to-board.sh crying    the one-file version (submodules/<module>/simple/)
# The program lands in ~/libpynq-5EWC0-2023-v0.2.6/applications/<module>/ on the board,
# where libpynq's Makefile and the fonts (../../fonts/) are found. Run it there with ./main.
# Password is "student" unless your ssh key is on the board.
set -e
cd "$(dirname "$0")/.."
m=$1
src=${SRC:-firmware}
b=${BOARD:-student@10.43.0.1}
d=libpynq-5EWC0-2023-v0.2.6/applications/$m
if [ -z "$m" ] || [ ! -d "submodules/$m/$src" ]; then
    echo "usage: $0 heartbeat | crying | decision-making | motor-driver"
    exit 1
fi
# shellcheck disable=SC2029  # $d is meant to expand here
ssh "$b" "mkdir -p $d"
# the two versions build to the same ./main: clear the other one's .c files first
# shellcheck disable=SC2029
ssh "$b" "rm -f $d/*.c $d/*.h $d/*.o"
scp submodules/"$m"/"$src"/* "$b:$d/"
# shellcheck disable=SC2029
ssh "$b" "cd $d && make"
echo "built on the board: ssh $b, then cd $d && ./main"
