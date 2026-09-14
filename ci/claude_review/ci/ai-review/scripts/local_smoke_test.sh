#!/usr/bin/env bash
set -euo pipefail

BASE=""
HEAD=""
if [ $# -ge 1 ]; then
    BASE="$1"
    HEAD="${2:-HEAD}"
fi

ROOT_DIR="$(cd "$(dirname "$0")/../../.." && pwd)"
cd "$ROOT_DIR"

if ! command -v claude >/dev/null 2>&1; then
    echo "ERROR: claude command not found" >&2
    exit 1
fi
if ! command -v jq >/dev/null 2>&1; then
    echo "ERROR: jq command not found" >&2
    exit 1
fi

if [ -n "$BASE" ]; then
  export CI_COMMIT_SHA="$HEAD"
  export CI_MERGE_REQUEST_DIFF_BASE_SHA="$BASE"
else
  unset CI_COMMIT_SHA || true
  unset CI_MERGE_REQUEST_DIFF_BASE_SHA || true
fi
export CI_MERGE_REQUEST_TARGET_BRANCH_NAME="${CI_MERGE_REQUEST_TARGET_BRANCH_NAME:-}"
export PROMPT_FILE="${PROMPT_FILE:-$ROOT_DIR/ci/ai-review/prompts/ai-review-prompt.md}"
export SCHEMA_FILE="${SCHEMA_FILE:-$ROOT_DIR/ci/ai-review/scripts/findings.schema.json}"
export SKIP_PUBLISH=1
export CC_MODEL="${CC_MODEL:-${ANTHROPIC_MODEL:-}}"

if [ -n "$BASE" ]; then
  echo "[INFO] Smoke test range: $BASE..$HEAD"
else
  echo "[INFO] Smoke test mode: working tree diff (git diff)"
fi
bash "$ROOT_DIR/ci/ai-review/scripts/review.sh"

echo "[INFO] Validating /tmp/findings.json"
jq -e '
  type=="object" and
  (.summary_markdown|type=="string") and
  (.findings|type=="array") and
  (all(.findings[]?; (.file|type=="string") and (.line|type=="number") and (.message|type=="string") and (.suggestion|type=="string")))
' /tmp/findings.json >/dev/null

echo "[OK] JSON shape check passed."
echo "[INFO] Findings count: $(jq '.findings|length' /tmp/findings.json)"
echo "[INFO] Output: /tmp/findings.json (normalized), /tmp/claude_raw.json (raw)"
if [ "${CC_TRACE_VERBOSE:-0}" = "1" ]; then
  STREAM_FILE="${CC_STREAM_FILE:-/tmp/claude_stream.jsonl}"
  AUDIT_FILE="${CC_AUDIT_FILE:-/tmp/claude_tool_audit.log}"
  echo "[INFO] Stream trace: ${STREAM_FILE}"
  echo "[INFO] Tool audit: ${AUDIT_FILE}"
  if [ ! -s "${AUDIT_FILE}" ]; then
    echo "[ERROR] CC_TRACE_VERBOSE=1 but no context tool-use records were captured." >&2
    exit 2
  fi
fi
