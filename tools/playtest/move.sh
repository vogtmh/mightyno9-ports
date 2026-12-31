#!/bin/zsh
# move.sh : record Beck's movement in the original (walk, jump, short hop, dash, dash jump) as per-frame traces
cd /tmp/mn9play
mkdir -p move
pawn=$(./mn9 cmd "getall MN9PlayerController Pawn" | grep -o "PersistentLevel\.MN9Spw09Pawn_[0-9]*'" | tr -d "'" | sed 's/PersistentLevel\.//')
run() {  # name, mn9 run script
  ./mn9 tp 29000 520 >/dev/null; sleep 1.2
  ./mn9 act MoveRight 60 >/dev/null; sleep 0.8   # face right (flat roof to y~29700+)
  ./mn9 cmd "!trace $pawn 80 180" >/dev/null
  ./mn9 run "$2" >/dev/null
  sleep 3.5
  cp trace.txt move/$1.txt
  echo "$1: $(wc -l < move/$1.txt) frames"
}
run walk "act MoveRight 1500"
run jump "act Jump 900"
run hop "act Jump 40"
run dash "act Dash 60"
run dashhold "act Dash 600"
run dashjump "exec PressActionKey EAK_MoveRight; act Dash 60; wait 0.1; act Jump 900; exec ReleaseActionKey EAK_MoveRight"
