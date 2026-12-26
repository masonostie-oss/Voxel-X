#!/bin/sh
# trial.sh <voxel-x repo> <work dir>: a small world made in each version from 1.0 to 1.8, opened and saved by this one
R=$1; T=$2; mkdir -p $T
CUR=$T/cur; mkdir -p $CUR
cc() { gcc -std=c99 -O2 -w -I$1/ow-core -I$1/core -D_DEFAULT_SOURCE $1/core/*.c $1/ow-core/*.c $2 -o $3 -lm; }
cc $R $R/tools/convtrial/dump.c $CUR/dump || exit 1
for v in 1.0:ac88004 1.1:e69be82 1.2:785026b 1.3:034e038 1.4:e86126d 1.5:91802ac 1.6:8608767 1.7:ddcf7d8 1.8:c80bc53; do
  n=${v%%:*}; c=${v##*:}; D=$T/v$n
  rm -rf $D; mkdir -p $D/src; (cd $R && git archive $c core ow-core | tar -x -C $D/src)
  cc $D/src $R/tools/convtrial/maker.c $D/maker && cc $D/src $R/tools/convtrial/dump.c $D/dump || { echo "$n: does not build"; continue; }
  (cd $D && ./maker world > make.log 2>&1) || { echo "$n: maker failed: $(tail -1 $D/make.log)"; continue; }
  (cd $D && ./dump world old.txt) || { echo "$n: its own dump failed"; continue; }
  rm -rf $D/conv; cp -r $D/world $D/conv
  (cd $D && $CUR/dump conv new.txt save && $CUR/dump conv again.txt) || { echo "$n: this version could not open or save it"; continue; }
  if cmp -s $D/old.txt $D/new.txt && cmp -s $D/new.txt $D/again.txt; then echo "$n: same ($(wc -l < $D/old.txt) lines; $(grep -c "^ent\|^mob" $D/old.txt) chests, signs, creatures and the like; $(grep -h 'maker:' $D/make.log | wc -l) blocks this version lacks)"
  else echo "$n: DIFFERS"; diff $D/old.txt $D/new.txt | head -8; diff $D/new.txt $D/again.txt | head -4; fi
done
