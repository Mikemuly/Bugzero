#!/usr/bin/env sh
set -eu

cd "$(dirname "$0")/.."

check_output() {
    program=$1
    expected=$2
    actual=$(./bugzero "$program")
    if [ "$actual" != "$expected" ]; then
        printf 'FAIL %s: expected <%s>, got <%s>\n' "$program" "$expected" "$actual" >&2
        exit 1
    fi
    printf 'PASS %s\n' "$program"
}

check_failure() {
    program=$1
    pattern=$2
    output=$(./bugzero "$program" 2>&1) && {
        printf 'FAIL %s: expected a nonzero exit\n' "$program" >&2
        exit 1
    }
    case "$output" in
        *"$pattern"*) printf 'PASS %s (error detected)\n' "$program" ;;
        *) printf 'FAIL %s: expected error containing <%s>, got <%s>\n' "$program" "$pattern" "$output" >&2; exit 1 ;;
    esac
}

check_output examples/counter.bg '55'
check_output examples/branch.bg '1'
check_output examples/arithmetic.bg '13
0'
check_output examples/comments.bg '9'
check_failure examples/divide_by_zero.bg 'division by zero'
check_failure examples/invalid_token.bg 'unexpected character'
check_failure examples/syntax_error.bg 'syntax error'
check_failure examples/undeclared.bg 'not declared'
check_failure examples/duplicate.bg 'already declared'
check_failure examples/integer_overflow.bg 'overflow'
check_failure examples/uninitialized.bg 'read before its declaration runs'
check_failure examples/integer_out_of_range.bg 'outside the signed 64-bit range'
check_failure examples/unterminated_comment.bg 'unterminated block comment'

tokens=$(./bugzero --tokens examples/tokens.bg)
case "$tokens" in
    *'LET'*'IDENTIFIER'*'answer'*'INTEGER'*'6'*'STAR'*'INTEGER'*'7'*'EOF'*)
        printf 'PASS token stream\n' ;;
    *) printf 'FAIL token stream: %s\n' "$tokens" >&2; exit 1 ;;
esac

set +e
folded=$(./bugzero examples/demo.bg)
folded_status=$?
unfolded=$(./bugzero tests/golden/programs/unfolded_demo.bg)
unfolded_status=$?
set -e
if [ "$folded_status" -ne 0 ] || [ "$unfolded_status" -ne 0 ] \
        || [ "$folded" != "$unfolded" ]; then
    printf 'FAIL folded/unfolded: folded <%s> (exit %s), unfolded <%s> (exit %s)\n' \
        "$folded" "$folded_status" "$unfolded" "$unfolded_status" >&2
    exit 1
fi
printf 'PASS folded output matches unfolded output\n'

sh tests/run-golden.sh

printf 'All Bugzero checks passed.\n'
