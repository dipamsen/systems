#!/usr/bin/env bash
set -u

cd "$(dirname "$0")" || exit 1

out=$(mktemp) || exit 1
err=$(mktemp) || exit 1
fixture=$(mktemp) || exit 1
tmpdir=$(mktemp -d) || exit 1
trap 'rm -rf "$out" "$err" "$fixture" "$tmpdir"' EXIT # clean tmp files on exit

failed=0

run_test() {
    local name=$1       # name of test
    local expected=$2   # out
    shift 2

    local ok=1

    bash -c "$1" >"$out" 2>"$err"
    local status=$?
    if [[ status -ne 0 ]]; then # pattern: if ! cmd then error
        printf 'FAIL [%s]: non-zero exit status (%d)\n' "$name" "$status"
        ok=0
    fi

    if ! cmp -s "$err" /dev/null; then
        printf 'FAIL [%s]: unexpected stderr:\n' "$name"
        cat "$err"
        ok=0
    fi

    printf "%b" "$expected" > $fixture

    if ! cmp -s "$out" "$fixture"; then
        printf 'FAIL [%s]: stdout mismatch:\n' "$name"
        cmp "$out" "$fixture"
        ok=0
    fi

    if [ "$ok" -eq 0 ]; then
        failed=1
    fi
}

run_fail() {
    local name=$1
    local cmd=$2
    local ok=1

    bash -c "$cmd" >"$out" 2>"$err"
    local status=$?
    if [ "$status" -eq 0 ]; then
        printf 'FAIL [%s]: expected non-zero exit status\n' "$name"
        ok=0
    fi
    if ! cmp -s "$out" /dev/null; then
        printf 'FAIL [%s]: expected empty stdout\n' "$name"
        ok=0
    fi
    if cmp -s "$err" /dev/null; then
        printf 'FAIL [%s]: expected error message on stderr\n' "$name"
        ok=0
    fi
    if [ "$ok" -eq 0 ]; then
        failed=1
    fi
}

printf 'red\nblue\ngreen\n' > "$tmpdir/colors.txt"

run_test "echo empty arg" "a  b\n"             '../build/utils echo a "" b'
run_test "echo wc"        "1 2 9\n"            '../build/utils echo red blue | ../build/utils wc'
run_test "cat"            "red\nblue\n"        "printf 'red\nblue\n' | ../build/utils cat"
run_test "hexdump"        "00000000  41 0a\n"  "printf 'A\n' | ../build/utils hexdump"
run_test "head"           "red\nblue\n"        "../build/utils head 2 '$tmpdir/colors.txt'"
run_test "head grep"      "blue\n"             "../build/utils head 2 '$tmpdir/colors.txt' | ../build/utils grep blue"
run_test "cp"             "red\nblue\ngreen\n" "../build/utils cp '$tmpdir/colors.txt' '$tmpdir/copy.txt' && ../build/utils cat < '$tmpdir/copy.txt'"

run_fail "unknown cmd"    "../build/utils nope"
run_fail "no args"        "../build/utils"


exit "$failed"
