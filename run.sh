#!/bin/bash

export LD_LIBRARY_PATH="$(pwd)/build/runtime_libs:$LD_LIBRARY_PATH"


BASE_DIRECTORY=$(pwd)
SCRIPT_FOLDER=$BASE_DIRECTORY/scripts

if [ "$1" == "heaptrack" ]; then
  USER_ARGS="${@:2}"
else
  USER_ARGS="$@"
fi

BINARY="./build/modengine"
COMMAND_ARGS="\
  -x native/main \
  -a sqldir=../afterworld/data/sql/ \
  --data ../afterworld/data/temp/ \
  -r ../afterworld/scenes/main.rawscene \
  --font ./res/fonts/ocr.ttf \
  $USER_ARGS"

#   --font ./res/fonts/ocr.ttf \

if [ "$1" == "validate" ]; then
  (
    cd ../ModEngine && "$BINARY" --validate ../afterworld/scenes
  )
elif [ "$1" == "gdb" ]; then
  (
    cd ../ModEngine && gdb "$BINARY" -ex "run  $COMMAND_ARGS"
  )
elif [ "$1" == "heaptrack" ]; then
  (
    cd ../ModEngine || exit 1
    heaptrack "$BINARY" $COMMAND_ARGS
    heaptrack_status=$?
    heaptrack_file=$(ls -t heaptrack.*.gz heaptrack.*.zst 2>/dev/null | head -n1)
    if [[ -n "$heaptrack_file" ]]; then
      mv "$heaptrack_file" ../afterworld/build/
    fi
    exit $heaptrack_status
  )
elif [ "$1" == "dry" ]; then
  echo "command: $COMMAND_ARGS"
  exit 1
elif [ "$1" == "connect" ]; then
  (
     cd ../ModEngine && bash -c "$BINARY -a config-server=127.0.0.1:8085 $COMMAND_ARGS"
  )
else 
  (
    cd ../ModEngine && bash -c "$BINARY $COMMAND_ARGS"
  )
fi 


