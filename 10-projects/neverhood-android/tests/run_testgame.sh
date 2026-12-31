#!/bin/sh
# Runs the stand-in game on the Linux build: run_testgame.sh <main binary> <folder from make_testgame.sh> [out folder]
# Fails unless every check in the log passed. Needs xvfb-run.
G=$(realpath "$2"); O=${3:-$G/run}; mkdir -p "$O"; rm -f "$O/shots/"*; M=$(realpath "$1"); cd "$O"
SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy} NH_HOME=$O NH_ROOT=$G NH_SHOT=4000 NH_SHOTOUT=1 NH_CLICK="100,300,2000" NH_KEYS="3000:1b;3300:41" \
  timeout 25 xvfb-run -a -s "-screen 0 1600x900x24" "$M"
grep -E "debug:|FATAL|fps|unknown|no native" neverhood.log
grep -q "RESULT: all passed" neverhood.log
