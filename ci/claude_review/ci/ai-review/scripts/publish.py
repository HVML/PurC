#!/usr/bin/env python3
import hashlib
import json
import os
import re
import sys
import urllib.error
import urllib.request
from typing import Dict, Optional, Set, Tuple


def _env(*keys: str, default: str = "") -> str:
    for key in keys:
        val = os.environ.get(key)
        if val:
            return val
    return default


API_URL = _env("CC_GITLAB_API_URL")
TOKEN = _env("CC_GITLAB_TOKEN")
PROJECT_ID = _env("CC_PROJECT_ID")
MR_IID = _env("CC_MR_IID")
SUMMARY_TAG = _env("CC_SUMMARY_TAG", default="<!-- claude-review-summary -->")
INLINE_TAG = _env("CC_INLINE_TAG", default="<!-- claude-review-inline -->")
MODEL_NAME = _env("CC_MODEL")
MAX_INLINE = int(_env("CC_MAX_INLINE", default="100"))
MAX_NON_DIFF_NOTE = int(_env("CC_MAX_NON_DIFF_NOTE", default="100"))
MAX_PER_FILE = int(_env("CC_MAX_PER_FILE", default="8"))
DEBUG_TRACE = _env("CC_TRACE", default="0") == "1"
SEVERITY_ZH = {
    "critical": "严重",
    "major": "主要",
    "minor": "轻微",
    "info": "信息",
}


def _format_model_line() -> str:
    if not MODEL_NAME:
        return ""
    return f"🤖 本次 AI Review 由 **{MODEL_NAME}** 执行。"


def _format_inline_body(finding: dict, fp: str) -> str:
    severity_raw = str(finding.get("severity", "info")).strip().lower()
    severity_label = SEVERITY_ZH.get(severity_raw, "信息")
    message = str(finding.get("message", "")).strip()
    suggestion = str(finding.get("suggestion", "")).strip()

    model_line = _format_model_line()
    body = f"**[{severity_label}]** {message}\n\n建议：{suggestion}\n\n"
    if model_line:
        body += f"{model_line}\n\n"
    body += f"{INLINE_TAG} <!-- ai-review-fp:{fp} -->"
    return body


def _format_note_body(*, header: str, file_path: str, line: int, message: str, suggestion: str, fp: str) -> str:
    model_line = _format_model_line()
    prefix = f"{header} " if header else ""
    s = f"{prefix}[{file_path}:{line}] {message}\n建议：{suggestion}\n\n"
    if model_line:
        s += f"{model_line}\n\n"
    s += f"{INLINE_TAG} <!-- ai-review-fp:{fp} -->"
    return s


def _format_non_diff_note_body(finding: dict, fp: str) -> str:
    file_path = str(finding.get("file", "")).strip()
    try:
        line = int(finding.get("line", 0))
    except (ValueError, TypeError):
        line = 0
    message = str(finding.get("message", "")).strip()
    suggestion = str(finding.get("suggestion", "")).strip()
    return _format_note_body(
        header="[非变更行问题]",
        file_path=file_path,
        line=line,
        message=message,
        suggestion=suggestion,
        fp=fp,
    )


def _format_inline_fallback_note_body(finding: dict, fp: str) -> str:
    file_path = str(finding.get("file", "")).strip()
    try:
        line = int(finding.get("line", 0))
    except (ValueError, TypeError):
        line = 0
    message = str(finding.get("message", "")).strip()
    suggestion = str(finding.get("suggestion", "")).strip()
    return _format_note_body(
        header="",
        file_path=file_path,
        line=line,
        message=message,
        suggestion=suggestion,
        fp=fp,
    )


def _format_summary_body(summary_markdown: str) -> str:
    model_line = _format_model_line()
    summary_markdown = f"**AI Review Summary**\n\n{summary_markdown}"
    if model_line:
        body = f"{summary_markdown}\n\n{model_line}\n{SUMMARY_TAG}"
    else:
        body = f"{summary_markdown}\n{SUMMARY_TAG}"
    return body


def _fatal(msg: str) -> None:
    print(f"ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def _request(path: str, method: str = "GET", payload: Optional[dict] = None) -> Tuple[Optional[int], Optional[str]]:
    url = f"{API_URL}{path}"
    headers = {"PRIVATE-TOKEN": TOKEN, "Accept": "application/json"}
    data = None
    if payload is not None:
        headers["Content-Type"] = "application/json"
        data = json.dumps(payload).encode("utf-8")
    req = urllib.request.Request(url, method=method, headers=headers, data=data)
    try:
        with urllib.request.urlopen(req, timeout=30) as resp:
            return resp.status, resp.read().decode("utf-8")
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode("utf-8", errors="replace")
    except (urllib.error.URLError, OSError, TimeoutError) as e:
        print(f"WARNING: request failed: {e}", file=sys.stderr)
        return None, None


def _json_request(path: str, method: str = "GET", payload: Optional[dict] = None):
    code, data = _request(path, method=method, payload=payload)
    if code is None or data is None:
        return None
    if code < 200 or code >= 300:
        print(f"WARNING: HTTP {code} for {method} {path}", file=sys.stderr)
        return None
    try:
        return json.loads(data)
    except json.JSONDecodeError:
        print(f"WARNING: non-JSON response for {method} {path}", file=sys.stderr)
        return None


def _parse_changed_lines(diff_path: str) -> Dict[str, Set[int]]:
    changed: Dict[str, Set[int]] = {}
    cur_file = None
    new_line = 0
    in_hunk = False
    with open(diff_path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("\\ No newline at end of file"):
                continue
            if line.startswith("diff --git "):
                in_hunk = False
            if not in_hunk and line.startswith("+++ "):
                path = line[4:].strip()
                if path == "/dev/null":
                    cur_file = None
                    continue
                if path.startswith("b/"):
                    cur_file = path[2:]
                else:
                    cur_file = path
                changed.setdefault(cur_file, set())
                continue
            if line.startswith("@@ "):
                m = re.search(r"\+(\d+)(?:,(\d+))?", line)
                if m:
                    new_line = int(m.group(1))
                    in_hunk = True
                continue
            if cur_file is None:
                continue
            if line.startswith("+"):
                changed[cur_file].add(new_line)
                new_line += 1
            elif line.startswith("-"):
                continue
            else:
                new_line += 1
    return changed


def _collect_existing_fingerprints() -> Set[str]:
    fps: Set[str] = set()
    per_page = 100
    for page in range(1, 100):
        notes = _json_request(
            f"/api/v4/projects/{PROJECT_ID}/merge_requests/{MR_IID}/notes?page={page}&per_page={per_page}"
        )
        if not isinstance(notes, list) or not notes:
            break
        for note in notes:
            body = note.get("body", "")
            for m in re.findall(r"ai-review-fp:([0-9a-f]{64})", body):
                fps.add(m)
        if len(notes) < per_page:
            break

    for page in range(1, 100):
        discussions = _json_request(
            f"/api/v4/projects/{PROJECT_ID}/merge_requests/{MR_IID}/discussions?page={page}&per_page={per_page}"
        )
        if not isinstance(discussions, list) or not discussions:
            break
        for d in discussions:
            for n in d.get("notes", []):
                body = n.get("body", "")
                for m in re.findall(r"ai-review-fp:([0-9a-f]{64})", body):
                    fps.add(m)
        if len(discussions) < per_page:
            break
    return fps


def _fingerprint(item: dict) -> str:
    seed = json.dumps(
        {
            "scope": f"{PROJECT_ID}:{MR_IID}",
            "file": item.get("file", ""),
            "line": item.get("line", ""),
            "severity": item.get("severity", ""),
            "category": item.get("category", ""),
            "message": item.get("message", ""),
            "suggestion": item.get("suggestion", ""),
        },
        sort_keys=True,
        ensure_ascii=False,
        separators=(",", ":"),
    )
    return hashlib.sha256(seed.encode("utf-8")).hexdigest()


def _post_note(body: str) -> bool:
    payload = {"body": body}
    code, _ = _request(f"/api/v4/projects/{PROJECT_ID}/merge_requests/{MR_IID}/notes", method="POST", payload=payload)
    return bool(code and 200 <= code < 300)


def _get_mr_version() -> Optional[dict]:
    versions = _json_request(f"/api/v4/projects/{PROJECT_ID}/merge_requests/{MR_IID}/versions")
    if not isinstance(versions, list) or not versions:
        return None
    return versions[0]


def _post_inline(finding: dict, version: dict, fp: str) -> bool:
    body = _format_inline_body(finding, fp)
    pos = {
        "position_type": "text",
        "base_sha": version.get("base_commit_sha"),
        "start_sha": version.get("start_commit_sha"),
        "head_sha": version.get("head_commit_sha"),
        "new_path": finding["file"],
        "new_line": int(finding["line"]),
    }
    payload = {"body": body, "position": pos}
    code, data = _request(
        f"/api/v4/projects/{PROJECT_ID}/merge_requests/{MR_IID}/discussions",
        method="POST",
        payload=payload,
    )
    if code and 200 <= code < 300:
        return True
    if DEBUG_TRACE and data:
        print(f"WARNING: inline publish failed HTTP {code}: {data}", file=sys.stderr)
    else:
        print(f"WARNING: inline publish failed HTTP {code}", file=sys.stderr)
    return False


def _publish_summary(summary_markdown: str) -> None:
    body = _format_summary_body(summary_markdown)
    if not _post_note(body):
        print("WARNING: failed to publish summary note", file=sys.stderr)


def _normalize_summary(summary_markdown: str) -> str:
    s = summary_markdown.strip()
    if "**评分**" in s and "总分:" not in s:
        s += "\n- 总分: 未提供（请补充）"
    if "**上下文覆盖说明**" not in s:
        s += "\n\n**上下文覆盖说明**\n- 未提供（请补充本次读取的文件/符号/命令范围）"
    return s


def main() -> None:
    if not (API_URL and TOKEN and PROJECT_ID and MR_IID):
        _fatal("missing required env: API/TOKEN/PROJECT_ID/MR_IID")
    if len(sys.argv) < 2:
        _fatal("usage: publish.py <findings.json>")

    try:
        with open(sys.argv[1], "r", encoding="utf-8") as f:
            report = json.load(f)
        if not isinstance(report, dict):
            raise ValueError("report root is not an object")
    except (OSError, json.JSONDecodeError, ValueError) as exc:
        print(f"WARNING: cannot read findings report: {exc}", file=sys.stderr)
        report = {}

    summary_markdown = str(report.get("summary_markdown", "")).strip()
    findings = report.get("findings", [])
    if not isinstance(findings, list):
        findings = []

    diff_file = os.environ.get("MR_DIFF_FILE", "/tmp/mr.diff")
    try:
        changed = _parse_changed_lines(diff_file)
    except OSError as exc:
        print(f"WARNING: cannot read review diff: {exc}", file=sys.stderr)
        changed = {}
    existing = _collect_existing_fingerprints()
    version = _get_mr_version()

    posted = 0
    posted_non_diff = 0
    per_file_count: Dict[str, int] = {}
    skipped_non_diff = 0
    skipped_missing_suggestion = 0
    skipped_limit = 0
    skipped_duplicate = 0
    skipped_invalid = 0

    for index, raw in enumerate(findings):
        if posted >= MAX_INLINE:
            skipped_limit += len(findings) - index
            break
        if not isinstance(raw, dict):
            skipped_invalid += 1
            continue
        file_path = str(raw.get("file", "")).strip()
        try:
            line = int(raw.get("line", 0))
        except (ValueError, TypeError):
            skipped_invalid += 1
            continue
        if not file_path or line <= 0:
            skipped_invalid += 1
            continue
        if not str(raw.get("suggestion", "")).strip():
            skipped_missing_suggestion += 1
            continue
        fp = _fingerprint(raw)
        if fp in existing:
            skipped_duplicate += 1
            continue

        is_changed_line = file_path in changed and line in changed[file_path]
        if not is_changed_line:
            skipped_non_diff += 1
            if posted_non_diff >= MAX_NON_DIFF_NOTE:
                skipped_limit += 1
                continue
            body = _format_non_diff_note_body(raw, fp)
            if _post_note(body):
                posted_non_diff += 1
                existing.add(fp)
            continue

        n = per_file_count.get(file_path, 0)
        if n >= MAX_PER_FILE:
            skipped_limit += 1
            continue

        if version:
            ok = _post_inline(raw, version, fp)
            if not ok:
                body = _format_inline_fallback_note_body(raw, fp)
                ok = _post_note(body)
        else:
            body = _format_inline_fallback_note_body(raw, fp)
            ok = _post_note(body)
        if ok:
            posted += 1
            per_file_count[file_path] = n + 1
            existing.add(fp)

    if not summary_markdown:
        summary_markdown = (
            "**结论**\n- AI Review 执行失败或未返回有效总结，请人工审查本次变更\n\n"
            "**主要风险**\n- 自动审查失败，存在漏检风险\n\n"
            "**后续建议**\n- 检查 `claude` 调用日志并重试；必要时执行人工 code review\n\n"
            "**评分**\n"
            "- 功能正确性与健壮性：0/40\n"
            "- 安全风险：0/30\n"
            "- 最佳实践：0/20\n"
            "- 性能与资源：0/5\n"
            "- Commits 规范：0/5\n"
            "- 总分: 0/100"
        )
    summary_markdown = _normalize_summary(summary_markdown)
    _publish_summary(summary_markdown)
    print(
        "Published findings: "
        f"inline={posted}, non_diff_note={posted_non_diff}; skipped(non-diff={skipped_non_diff}, duplicate={skipped_duplicate}, "
        f"limit={skipped_limit}, missing_suggestion={skipped_missing_suggestion}, invalid={skipped_invalid})",
        file=sys.stderr,
    )


if __name__ == "__main__":
    main()
