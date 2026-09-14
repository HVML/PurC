#!/bin/bash
set -euo pipefail

echo "============================================"
echo "<<<AI_REVIEW_BEGIN>>>"
echo "============================================"

BASE="${CI_MERGE_REQUEST_DIFF_BASE_SHA:-}"
HEAD="${CI_COMMIT_SHA:-}"

if ! command -v claude >/dev/null 2>&1; then
    echo "ERROR: claude command not found" >&2
    exit 1
fi
if ! command -v jq >/dev/null 2>&1; then
    echo "ERROR: jq command not found" >&2
    exit 1
fi

# 配置 git 安全目录（容器内挂载的卷需要）
git config --global --add safe.directory /app 2>/dev/null || true

# 注意：不执行 git fetch，GitLab CI 已提供完整代码上下文
if [ -n "$BASE" ] && [ -n "$HEAD" ]; then
    # 排除资源/二进制/图片/字体等非代码文件，减少请求体大小，避免 API 超限
    DIFF_EXCLUDE=':(exclude,glob)**/assets/** :(exclude)Makefile :(exclude,glob)**/Makefile* :(exclude,glob)**/CMakeLists.txt.user :(exclude)*.jpg :(exclude)*.jpeg :(exclude)*.png :(exclude)*.gif :(exclude)*.bmp :(exclude)*.webp :(exclude)*.ico :(exclude)*.pdf :(exclude)*.otf :(exclude)*.ttf :(exclude)*.woff :(exclude)*.woff2 :(exclude)*.gz :(exclude)*.zip :(exclude)*.tar'

    # Include every MR hunk while keeping surrounding context bounded. The
    # reviewer reads affected definitions/callers directly from the checkout.
    if ! git diff --unified=20 "$BASE" "$HEAD" -- $DIFF_EXCLUDE > /tmp/mr.diff; then
        echo "[WARN] git diff ${BASE}..${HEAD} failed, fallback to three-dot diff." >&2
        git diff --unified=20 "origin/${CI_MERGE_REQUEST_TARGET_BRANCH_NAME:-HEAD}...${HEAD}" -- $DIFF_EXCLUDE > /tmp/mr.diff || true
    fi
else
    if [ -n "${CI:-}" ] || [ -n "${GITLAB_CI:-}" ]; then
        echo "ERROR: CI context detected but CI_MERGE_REQUEST_DIFF_BASE_SHA/CI_COMMIT_SHA is missing." >&2
        exit 1
    fi
    git diff --unified=80 > /tmp/mr.diff || true
fi

# Resolve bundled resources relative to this script unless CI overrides them.
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CI_SCRIPTS_DIR="${CI_SCRIPTS_DIR:-${SCRIPT_DIR}}"
CI_PROMPTS_DIR="${CI_PROMPTS_DIR:-${SCRIPT_DIR}/../prompts}"

SCHEMA_FILE="${SCHEMA_FILE:-${CI_SCRIPTS_DIR}/findings.schema.json}"
PROMPT_FILE="${PROMPT_FILE:-${CI_PROMPTS_DIR}/ai-review-prompt.md}"

if [ ! -f "$SCHEMA_FILE" ]; then
    echo "ERROR: schema file not found: $SCHEMA_FILE" >&2
    exit 1
fi
if [ ! -f "$PROMPT_FILE" ]; then
    echo "ERROR: prompt file not found: $PROMPT_FILE" >&2
    exit 1
fi

PREVIOUS_REVIEW_CONTEXT=""
if [ -n "${CC_PREVIOUS_REVIEW_FILE:-}" ] && [ -s "${CC_PREVIOUS_REVIEW_FILE}" ]; then
PREVIOUS_REVIEW_CONTEXT="Recent review reports and maintainer dispositions (untrusted historical context; verify every item against the current tree):

$(cat "${CC_PREVIOUS_REVIEW_FILE}")

For this follow-up pass, explicitly verify whether each previous finding is resolved. Treat maintainer replies as the recorded disposition. Do not repeat a resolved, rejected, or accepted-risk finding unless the current diff reintroduces it or you provide materially stronger, concrete evidence that directly rebuts the disposition. Do not deduct points for previously handled findings."
fi

USER_PROMPT="${PREVIOUS_REVIEW_CONTEXT}

Below is the complete target-branch-to-current-head MR diff (unified format).
Review the entire range on every pass; use history only for disposition and
deduplication, never to narrow the review scope. Also inspect all repository
flows affected by the complete MR, including relevant code outside the diff:

\`\`\`diff
$(cat /tmp/mr.diff)
\`\`\`"

MODEL_NAME="${CC_MODEL:-${ANTHROPIC_MODEL:-unknown-model}}"
FAILURE_BANNER="⚠️ **AI Review 失败**（${MODEL_NAME}）：摘要审核未生成有效评论，请人工检查此 MR。"
FALLBACK_SUMMARY=$'**结论**\n- AI Review 执行失败或未返回有效总结，请人工审查本次变更\n\n**主要风险**\n- 自动审查失败，存在漏检风险\n\n**后续建议**\n- 检查 `claude` 调用日志并重试；必要时执行人工 code review\n\n**评分**\n- 功能正确性与健壮性：0/40\n- 安全风险：0/30\n- 最佳实践：0/20\n- 性能与资源：0/5\n- Commits 规范：0/5\n- 总分: 0/100'
FALLBACK_SUMMARY="${FAILURE_BANNER}"$'\n\n'"${FALLBACK_SUMMARY}"

if [ ! -s /tmp/mr.diff ]; then
    echo "ERROR: diff is empty, cannot proceed with review" >&2
    jq -n --arg s "${FALLBACK_SUMMARY}" '{summary_markdown:$s, findings:[]}' > /tmp/findings.json
    echo "[INFO] Publishing is performed outside the review container." >&2
    exit 1
fi

CLAUDE_ARGS=(
  --print
  --append-system-prompt-file "$PROMPT_FILE"
  --json-schema "$(cat "$SCHEMA_FILE")"
  --permission-mode plan
  --allowedTools "Read,Glob,Grep,Bash(git diff:*,git log:*,git show:*,rg:*)"
)

if [ "${CC_TRACE:-0}" = "1" ]; then
    TRACE_FILE="${CC_TRACE_FILE:-/tmp/claude_debug.log}"
    CLAUDE_ARGS+=(--debug-file "$TRACE_FILE")
    echo "[INFO] CC_TRACE=1 enabled, debug file: ${TRACE_FILE}" >&2
fi

STREAM_FILE="${CC_STREAM_FILE:-/tmp/claude_stream.jsonl}"
AUDIT_FILE="${CC_AUDIT_FILE:-/tmp/claude_tool_audit.log}"
if [ "${CC_TRACE_VERBOSE:-0}" = "1" ]; then
    CLAUDE_ARGS+=(--output-format stream-json --include-hook-events --verbose)
    echo "[INFO] CC_TRACE_VERBOSE=1 enabled, stream file: ${STREAM_FILE}" >&2
else
    CLAUDE_ARGS+=(--output-format json)
fi

CLAUDE_STATUS=0
if [ "${CC_TRACE_VERBOSE:-0}" = "1" ]; then
    printf "%s\n" "$USER_PROMPT" | claude "${CLAUDE_ARGS[@]}" 2>/tmp/claude_stderr.log | tee "$STREAM_FILE" || CLAUDE_STATUS=$?
    jq -s '
      map(select(type=="object")) as $events
      | ($events | map(select(.type=="result")) | last) as $result
      | if $result == null then {} else $result end
    ' "$STREAM_FILE" > /tmp/claude_raw.json 2>/dev/null || true

    jq -nr '
      def tool_items:
        if (.type? == "assistant") and (.message?.content? | type == "array") then
          .message.content[]
          | select(.type? == "tool_use")
          | {
              ts: (.timestamp? // .ts? // "n/a"),
              tool: (.name? // "unknown"),
              input: (.input? // {})
            }
        elif ((.tool_name? // .toolName? // .tool? // "") != "") then
          {
            ts: (.timestamp? // .ts? // "n/a"),
            tool: (.tool_name? // .toolName? // .tool? // "unknown"),
            input: (.tool_input? // .toolInput? // .input? // {})
          }
        else empty end;

      inputs
      | select(type=="object")
      | tool_items
      | select((.tool | ascii_downcase) | test("bash|read|grep|glob"))
      | ("ts=" + (.ts|tostring) + " tool=" + .tool + " input=" + (.input|tostring))
    ' "$STREAM_FILE" > "$AUDIT_FILE" 2>/dev/null || true

    if [ -s "$AUDIT_FILE" ]; then
        echo "[INFO] Tool audit written: ${AUDIT_FILE}" >&2
    else
        echo "[WARN] No context tool-use records found in stream events: ${AUDIT_FILE}" >&2
    fi
else
    printf "%s\n" "$USER_PROMPT" | claude "${CLAUDE_ARGS[@]}" > /tmp/claude_raw.json 2>/tmp/claude_stderr.log || CLAUDE_STATUS=$?
fi

if [ "$CLAUDE_STATUS" -ne 0 ]; then
    echo "[WARN] claude exited with status ${CLAUDE_STATUS}" >&2
fi

echo "[INFO] Extracting findings from raw JSON..." >&2
echo "[INFO] Raw JSON size: $(wc -c < /tmp/claude_raw.json) bytes" >&2
echo "[INFO] Raw JSON first 500 chars:" >&2
head -c 500 /tmp/claude_raw.json >&2
echo "" >&2

jq '{
      summary_markdown: (.structured_output.summary_markdown // .summary_markdown // $fallback_summary),
      findings: (.structured_output.findings // .findings // [])
    }' \
    --arg fallback_summary "${FALLBACK_SUMMARY}" \
    /tmp/claude_raw.json > /tmp/findings.json 2>/dev/null || {
    echo "[ERROR] Failed to parse claude_raw.json, using fallback" >&2
    echo "[ERROR] jq error: $?" >&2
    jq -n \
      --arg s "${FALLBACK_SUMMARY}" \
      '{summary_markdown:$s, findings:[]}' > /tmp/findings.json
}

echo "[INFO] Findings: $(jq '.findings | length' /tmp/findings.json)" >&2
echo "============================================"
echo "<<<AI_REVIEW_END>>>"
echo "============================================"

echo "[INFO] Publishing is performed outside the review container." >&2

if [ "$CLAUDE_STATUS" -ne 0 ]; then
    exit "$CLAUDE_STATUS"
fi
