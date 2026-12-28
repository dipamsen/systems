#!/usr/bin/env bash
set -u

cd "$(dirname "$0")" || exit 1
mkdir -p build
cc -std=c17 -Wall -Wextra -Werror -g say.c -o build/say || exit 1

out=$(mktemp) || exit 1
err=$(mktemp) || exit 1
trap 'rm -f "$out" "$err"' EXIT # clean tmp files on exit

failed=0

run_test() {
    local name=$1       # name of test
    local fixture=$2    # out file
    shift 2

    local ok=1

    ./build/say "$@" >"$out" 2>"$err"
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

    if ! cmp -s "$out" "$fixture"; then
        printf 'FAIL [%s]: stdout mismatch:\n' "$name"
        cmp "$out" "$fixture"
        ok=0
    fi

    if [ "$ok" -eq 0 ]; then
        failed=1
    fi
}

run_test "no args"   fixtures/001.txt
run_test "one word"  fixtures/002.txt hello
run_test "two words" fixtures/003.txt hello world

exit "$failed"