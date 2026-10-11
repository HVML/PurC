#!/bin/sh

export PURC_EXECUTOR_PATH=`pwd`/lib
export PURC_DVOBJS_PATH=`pwd`/lib
export PURC_FETCHER_EXEC_PATH=`pwd`/bin
# Timestamp fixtures set and restore their own timezone; preserve caller TZ.

SHOW_STDERR=${SHOW_STDERR:-0}
USE_VALGRIND=${USE_VALGRIND:-0}
TEST_PROGS=$(find "${1:-Source/test}" -name 'test_*' -perm -u+x -type f) || exit 1
if [ -z "$TEST_PROGS" ]; then
    echo "ERROR: no owner-executable test_* files found under ${1:-Source/test}; check build output and permissions" >&2
    exit 1
fi
VALGRIND="valgrind --leak-check=full --num-callers=100 --error-exitcode=1"
VALGRIND="${VALGRIND} --exit-on-first-error=yes"
#VALGRIND="${VALGRIND} --suppressions=/usr/lib/x86_64-linux-gnu/valgrind/default.supp"
VALGRIND="${VALGRIND} --suppressions=/usr/share/glib-2.0/valgrind/glib.supp"
VALGRIND="${VALGRIND} --suppressions=Source/valgrind/valgrind.supp"


total_passed=0
total_failed=0
total_crashed=0

test_failed=""
test_crashed=""

truncate -s 0 /var/tmp/purc-tests.log

for x in $TEST_PROGS; do
    echo ">> Start of $x"
    if test $USE_VALGRIND -eq 0; then
        if test $SHOW_STDERR -eq 0; then
            echo ">> STDERR OF $x" >> /var/tmp/purc-tests.log
            ./$x 2>> /var/tmp/purc-tests.log
            RESULT=$?
            echo "<< END OF STDERR OF $x" >> /var/tmp/purc-tests.log
            echo "" >> /var/tmp/purc-tests.log
        else
            ./$x
            RESULT=$?
        fi
    else
        ${VALGRIND} ./$x || exit
        RESULT=$?
    fi

    if test $RESULT -eq 0; then
        total_passed=$((total_passed + 1))
    elif test $RESULT -gt 128; then
        total_crashed=$((total_crashed + 1))
        test_crashed="$x $test_crashed"
    else
        total_failed=$((total_failed + 1))
        test_failed="$x $test_failed"
    fi
    echo "<< End of $x"
    echo ""
done

total=$((total_passed + total_failed + total_crashed))

echo "#######"
echo "# Tests run:        $total"
echo "# Passed:           $total_passed"
echo "# Failed:           $total_failed"
echo "# Crashed:          $total_crashed"
echo "#######"

if test $total_failed -ne 0; then
    echo "Failed tests:"
    for x in $test_failed; do
        echo $x
    done
fi

if test $total_crashed -ne 0; then
    echo "Crashed tests:"
    for x in $test_crashed; do
        echo $x
    done
fi
if test $total_failed -ne 0 || test $total_crashed -ne 0; then
    exit 1
fi
exit 0
