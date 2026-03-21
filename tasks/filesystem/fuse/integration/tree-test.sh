#!/usr/bin/env bash
source $(dirname ${BASH_SOURCE[0]})/assert.sh

PROG=`realpath $1`
UNITSNUM=${UNITSNUM:-17}
MNTDIR=`mktemp -d`
export PATH="/Library/Filesystems/macfuse.fs/Contents/Resources:$PATH"

unmount_dir() {
    if command -v fusermount >/dev/null 2>&1; then
        fusermount -u "$1"
    else
        umount "$1"
    fi
}

cleanup() {
    echo Remove mountpoint $MNTDIR
    unmount_dir "$MNTDIR" || (echo "Trying sudo..."; sudo fusermount -u "$MNTDIR" || sudo umount "$MNTDIR")
    rmdir $MNTDIR
}

trap cleanup EXIT INT

# Test section

echo Mount $MNTDIR by $PROG
assert $PROG --units=$UNITSNUM $MNTDIR

assert [[ -f $MNTDIR/ctrl ]]
for i in `seq 0 $((UNITSNUM-1))`; do
    DIR=$MNTDIR/unit$i
    assert [[ -d $DIR ]]
    assert [[ -f $DIR/lram ]]
    assert [[ -f $DIR/pram ]]
done

# End of test section

if [[ $RESULT -ne 0 ]]; then
    printf "\n****************FAILED****************\n"
else
    printf "\nAll is fine!\n"
fi

exit $RESULT
