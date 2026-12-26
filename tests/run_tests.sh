#!/bin/sh
# Runs every case in tests/cases.txt and prints PASS or FAIL for each.
# Exit status is 1 if any case fails.
# RUN is an optional command prefix; ThreadSanitizer builds need
# RUN="setarch -R" on kernels with high-entropy address randomization.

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
    $RUN ./minios $args >"$tmp_out" 2>"$tmp_err"
    status=$?

    ok=0
    case "$expected" in
        error)
            [ "$status" -eq 1 ] && [ "$(wc -l <"$tmp_err")" -eq 1 ] && ok=1 ;;
        notimpl)
            [ "$status" -eq 1 ] && [ "$(cat "$tmp_out")" = "not implemented" ] && ok=1 ;;
        verified)
            [ "$status" -eq 0 ] && tail -n 1 "$tmp_out" | grep -q '^VERIFIED' && ok=1 ;;
        deadlock)
            [ "$status" -eq 2 ] && grep -q '^DEADLOCK suspected' "$tmp_out" && ok=1 ;;
        *)
            [ "$status" -eq 0 ] && cmp -s "$tmp_out" "tests/$expected" && ok=1 ;;
    esac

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
