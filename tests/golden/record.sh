#!/usr/bin/env sh
# Regenerate tests/golden/expected from the current binary.
# This is a maintenance tool: tests/run-golden.sh never calls it.
# Review the resulting diff before committing it.
set -eu

cd "$(dirname "$0")/../.."

cases=tests/golden/cases.txt
expected=tests/golden/expected

mkdir -p "$expected"

cases_seen=0

while IFS='|' read -r name mode source || [ -n "$name" ]; do
    case "$name" in
        ''|'#'*) continue ;;
    esac
    cases_seen=$((cases_seen + 1))

    case "$mode" in
        run) set -- "$source" ;;
        tokens) set -- --tokens "$source" ;;
        bytecode) set -- --dump-bytecode "$source" ;;
        bytecode-unopt) set -- --dump-unoptimized-bytecode "$source" ;;
        ast) set -- --dump-ast "$source" ;;
        ir) set -- --dump-ir "$source" ;;
        opt-ir) set -- --dump-optimized-ir "$source" ;;
        *)
            printf 'Unknown mode <%s> for %s\n' "$mode" "$name" >&2
            exit 1
            ;;
    esac

    set +e
    ./bugzero "$@" > "$expected/$name.stdout" 2> "$expected/$name.stderr"
    status=$?
    set -e

    printf '%s\n' "$status" > "$expected/$name.exit"
    printf 'recorded %s (exit %s)\n' "$name" "$status"
done < "$cases"

if [ "$cases_seen" -eq 0 ]; then
    printf 'No golden cases found in %s\n' "$cases" >&2
    exit 1
fi
