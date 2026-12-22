#!/bin/bash
# Dispatch the xnu build and wait for it.
#
# GitHub-hosted macOS runners are short on capacity. A job can sit in the
# queue for about 15 minutes and then be cancelled before any step runs:
#   "The job was not acquired by Runner of type hosted even after multiple attempts"
# That is not a build error. This script detects it and tries the next runner
# label. A real build error (steps did run) is reported and not retried.
#
# Usage: tools/ci-build.sh [label ...]
#   default labels: macos-15 macos-15-intel
# Env: REF (branch, default gpu-bringup), OUT (download dir, default ./out-ci),
#      ROUNDS (passes over the label list, default 3), POLL (seconds, default 20),
#      RUN (run id to wait for instead of dispatching a new run)
set -u

REF=${REF:-gpu-bringup}
OUT=${OUT:-out-ci}
ROUNDS=${ROUNDS:-3}
POLL=${POLL:-20}
WORKFLOW=xnu.yml
REPO=${REPO:-Softkacpix/ios-galaxy-s8}

if [ $# -gt 0 ]; then LABELS=("$@"); else LABELS=(macos-15 macos-15-intel); fi

say() { printf '%s\n' "$*" >&2; }
# GH_REPO: gh needs the repo when it runs outside a git checkout, and `gh api`
# has no -R flag, so set the repo once for every gh call here.
export GH_REPO="$REPO"
ghr() { gh "$@"; }

dispatch() {
  local label=$1 before id i
  # The new run does not show up in the list at once, and the newest run
  # before the dispatch is the one that is already done. Compare ids.
  before=$(ghr run list --workflow="$WORKFLOW" --branch "$REF" --limit 1 \
    --json databaseId --jq '.[0].databaseId')
  ghr workflow run "$WORKFLOW" --ref "$REF" \
    -f machine_config=A5XELTE -f kernel_config=DEVELOPMENT \
    -f keep_going=true -f runs_on="$label" >/dev/null || return 1
  for i in $(seq 1 12); do
    sleep 5
    id=$(ghr run list --workflow="$WORKFLOW" --branch "$REF" --limit 1 \
      --json databaseId --jq '.[0].databaseId')
    if [ -n "$id" ] && [ "$id" != "$before" ]; then
      echo "$id"
      return 0
    fi
  done
  say "dispatch: no new run appeared for label $label"
  return 1
}

# Prints: no-runner | running | success | failed <exit>
wait_run() {
  local id=$1 job state steps runner conclusion
  while :; do
    # tab separator: runner_name contains spaces ("GitHub Actions 1000000063")
    job=$(ghr api "repos/{owner}/{repo}/actions/runs/$id/jobs" --jq \
      '.jobs[0] | [.status, (.conclusion // "-"), (.runner_name // ""), (.steps|length)] | @tsv' 2>/dev/null)
    [ -z "$job" ] && { sleep "$POLL"; continue; }
    IFS=$'\t' read -r state conclusion runner steps <<<"$job"
    case "$state" in
      completed)
        if [ "$conclusion" = success ]; then echo success; return; fi
        if [ "$conclusion" = cancelled ]; then echo no-runner; return; fi
        if [ -z "$runner" ]; then echo no-runner; return; fi
        if [ "$steps" = 0 ]; then echo no-runner; return; fi
        echo "failed"; return
        ;;
      *) sleep "$POLL" ;;
    esac
  done
}

download() {
  rm -rf "$OUT" && mkdir -p "$OUT"
  ghr run download "$1" -n xnu-kernel -D "$OUT" && say "kernel in $OUT"
}

# Attach to an existing run (RUN=123): the runner may still pick it up or a
# previous wait may have been cut short.
if [ -n "${RUN:-}" ]; then
  say "waiting for run $RUN"
  result=$(wait_run "$RUN")
  case "$result" in
    success) say "build OK, run $RUN"; download "$RUN"; exit $? ;;
    no-runner) say "run $RUN: no runner was ever assigned (hosted macOS capacity)"; exit 1 ;;
    failed) say "run $RUN: build failed after steps ran, last log lines:";
            ghr run view "$RUN" --log-failed 2>/dev/null | tail -40 >&2; exit 1 ;;
  esac
  exit 1
fi

rc=1
for round in $(seq 1 "$ROUNDS"); do
  for label in "${LABELS[@]}"; do
    say "== round $round, runner label: $label"
    id=$(dispatch "$label") || { say "dispatch failed"; continue; }
    say "run $id queued"
    result=$(wait_run "$id")
    case "$result" in
      success)
        say "build OK, run $id"
        download "$id" && rc=0
        exit $rc
        ;;
      no-runner)
        say "run $id: no runner was ever assigned (hosted macOS capacity), trying next label"
        ;;
      failed)
        say "run $id: build failed after steps ran, last log lines:"
        ghr run view "$id" --log-failed 2>/dev/null | tail -40 >&2
        exit 1
        ;;
      *)
        say "run $id: no result, trying next label"
        ;;
    esac
  done
done
say "no runner was assigned after $ROUNDS rounds; GitHub macOS capacity is the cause, try later"
exit 1
