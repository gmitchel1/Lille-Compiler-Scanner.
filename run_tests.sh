#!/bin/sh
# Gracie Mitchell | CSC-4510 | Error Recovery / Completed Compiler Phase
# Regression tests for the complete compiler.
#
#   ./run_tests.sh            run every test program and compare the compiler's complete output
#                             (errors + symbol-table dumps) with expected_output/
#   ./run_tests.sh --update   re-create expected_output/ from the current compiler (after the new
#                             output has been checked by hand)
#
# The timing in "Execution completed in N milliseconds" is replaced by N before comparing.
# Each run is limited to 5 seconds, so an infinite loop shows up as a failure instead of a hang.

cd "$(dirname "$0")" || exit 1
[ -x ./compiler ] || make -s || exit 1

update=0
[ "$1" = "--update" ] && update=1

pass=0; fail=0
for src in program[1-9] scanner_tests/*.lille parser_tests/*.lille semantic_tests/*.lille \
           static_semantic_tests/*.lille recovery_tests/*.lille; do
    [ -f "$src" ] || continue
    expected="expected_output/$src.out"
    actual=$(timeout 5 ./compiler "$src" 2>&1; echo "exit status: $?")
    actual=$(printf '%s\n' "$actual" | sed 's/completed in [0-9]* milliseconds/completed in N milliseconds/')
    if [ $update -eq 1 ]; then
        mkdir -p "$(dirname "$expected")"
        printf '%s\n' "$actual" > "$expected"
        continue
    fi
    if [ -f "$expected" ] && [ "$(cat "$expected")" = "$actual" ]; then
        pass=$((pass + 1))
    else
        fail=$((fail + 1))
        echo "FAIL: $src"
        [ -f "$expected" ] && printf '%s\n' "$actual" | diff "$expected" - | head -20
    fi
    # one-line summary of what the compiler reported for this program
    errs=$(printf '%s\n' "$actual" | grep -c '^\*\*\* .*ERROR')
    printf '  %-55s %s error message(s)\n' "$src" "$errs"
done

if [ $update -eq 1 ]; then
    echo "expected_output/ updated."
else
    echo "----------------------------------------------------------------"
    echo "$pass passed, $fail failed."
    [ $fail -eq 0 ]
fi
