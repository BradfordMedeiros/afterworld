#!/bin/bash

set -e 

(
	cd ../gameresources/ && make -j8 all
)

mkdir -p ./build
mkdir -p ./build/afterworld
mkdir -p ./build/ModEngine/build

cp ../ModEngine/build/modengine ./build/ModEngine/build
cp -r ../ModEngine/build/runtime_libs/ ./build
cp -r ./data ./build/afterworld
cp ./run.sh ./build/afterworld

(cd ../ModEngine && ./build/modengine --package ../afterworld/build/game.mod --pak ./res --pak ./docs/ --pak ../gameresources/build --pak ../gameresources/particles/ --pak ../afterworld/scenes/ --pak ../afterworld/design/ --pak ../gameresources/sound/ --pak ../gameresources/video --pak ../gameresources/textures/  --pak ../gameresources/ui/ --pak ../afterworld/shaders/  --pak ../afterworld/data/ --pak ../gameresources/skybox/)
#strip ./build/ModEngine/build/modengine
cp ./build-run.sh ./build/run.sh

(cd ../ModEngine && ./build/modengine --export-steam ../afterworld/build/steam/)

echo -n "" >  ../afterworld/build/source-commits.txt
echo "ModEngine: $(git -C ../ModEngine rev-parse HEAD)" >> ../afterworld/build/source-commits.txt
echo "afterworld: $(git -C . rev-parse HEAD)" >> ../afterworld/build/source-commits.txt
echo "gameresources: $(git -C ../gameresources rev-parse HEAD)" >> ../afterworld/build/source-commits.txt
