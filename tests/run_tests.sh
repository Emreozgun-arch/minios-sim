#!/bin/sh
# Runs every case in tests/cases.txt and prints PASS or FAIL for each.
# Exit status is 1 if any case fails.

cd "$(dirname "$0")/.." || exit 1
pass=0
fail=0
tmp_out=$(mktemp)
tmp_err=$(mktemp)
trap 'rm -f "$tmp_out" "$tmp_err"' EXIT

while IFS='|' read -r expected args; do
    expected=$(echo "$expected" | tr -d ' ')
    case "$expected" in
        ''|'#'*) continue ;;
    esac
    args=$(echo "$args" | sed 's/^ *//; s/ *$//')

    # shellcheck disable=SC2086  # args must split into words
    ./minios $args >"$tmp_out" 2>"$tmp_err"
    status=$?

    if [ "$expected" = error ]; then
        if [ "$status" -eq 1 ] && [ "$(wc -l <"$tmp_err")" -eq 1 ]; then
            ok=1
        else
            ok=0
        fi
    else
        if [ "$status" -eq 0 ] && cmp -s "$tmp_out" "tests/$expected"; then
            ok=1
        else
            ok=0
        fi
    fi

    if [ "$ok" -eq 1 ]; then
        echo "PASS  $args"
        pass=$((pass + 1))
    else
        echo "FAIL  $args"
        fail=$((fail + 1))
    fi
done <tests/cases.txt

echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
