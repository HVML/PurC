#!/usr/bin/env python3
"""Fetch recent AI-review reports, findings, and their human dispositions."""

import json
import os
import re
import sys
import urllib.error
import urllib.parse
import urllib.request


def get_json(url: str, token: str):
    request = urllib.request.Request(
        url, headers={"PRIVATE-TOKEN": token, "Accept": "application/json"}
    )
    with urllib.request.urlopen(request, timeout=30) as response:
        return json.load(response)


def get_pages(url: str, token: str):
    items = []
    separator = "&" if "?" in url else "?"
    for page in range(1, 100):
        batch = get_json(f"{url}{separator}per_page=100&page={page}", token)
        if not isinstance(batch, list) or not batch:
            break
        items.extend(batch)
        if len(batch) < 100:
            break
    return items


def main() -> int:
    api = os.environ.get("CC_GITLAB_API_URL", "").rstrip("/")
    token = os.environ.get("CC_GITLAB_TOKEN", "")
    project = urllib.parse.quote(os.environ.get("CC_PROJECT_ID", ""), safe="")
    mr = os.environ.get("CC_MR_IID", "")
    output = sys.argv[1] if len(sys.argv) > 1 else ""
    if not all((api, token, project, mr, output)):
        return 0

    mr_api = f"{api}/api/v4/projects/{project}/merge_requests/{mr}"
    missing_sections = []
    try:
        notes = get_pages(
            f"{mr_api}/notes?sort=desc&order_by=created_at", token
        )
    except (OSError, ValueError, urllib.error.URLError) as error:
        print(f"WARNING: cannot list MR notes: {error}", file=sys.stderr)
        notes = []
        missing_sections.append("notes")
    summaries = []
    latest_sha = ""
    review_job_ids = []
    for note in notes:
        body = str(note.get("body", ""))
        match = re.search(r"<!-- claude-review-summary:(\d+)(?::[0-9a-f]{40})? -->", body)
        if match is None:
            continue
        try:
            job = get_json(
                f"{api}/api/v4/projects/{project}/jobs/{match.group(1)}", token
            )
        except (OSError, ValueError, urllib.error.URLError) as error:
            print(
                f"WARNING: cannot resolve summary job {match.group(1)}: {error}",
                file=sys.stderr,
            )
            continue
        sha = str(job.get("commit", {}).get("id", ""))
        if not re.fullmatch(r"[0-9a-f]{40}", sha):
            continue
        if not latest_sha:
            latest_sha = sha
        if len(summaries) < 3:
            summaries.append(body)
            review_job_ids.append(match.group(1))

    relevant_notes = []
    job_pattern = re.compile(
        r"claude-review-inline:(?:" + "|".join(map(re.escape, review_job_ids)) + r")"
    ) if review_job_ids else None
    for note in notes:
        body = str(note.get("body", ""))
        if (job_pattern and job_pattern.search(body)) or body.startswith("✅ 审核问题 #"):
            relevant_notes.append(f"- note #{note.get('id')}: {body}")

    try:
        discussions = get_pages(f"{mr_api}/discussions", token)
    except (OSError, ValueError, urllib.error.URLError) as error:
        print(f"WARNING: cannot list MR discussions: {error}", file=sys.stderr)
        discussions = []
        missing_sections.append("discussions")
    relevant_discussions = []
    for discussion in discussions:
        discussion_notes = discussion.get("notes", [])
        if not any(job_pattern and job_pattern.search(str(n.get("body", "")))
                   for n in discussion_notes):
            continue
        resolved = all(not n.get("resolvable") or n.get("resolved")
                       for n in discussion_notes)
        lines = [f"- discussion {discussion.get('id')} resolved={str(resolved).lower()}"]
        for note in discussion_notes:
            lines.append(f"  - note #{note.get('id')}: {str(note.get('body', ''))}")
        relevant_discussions.append("\n".join(lines))

    # Discussions are returned oldest-first on some GitLab versions. Keep the
    # newest dispositions first so truncation cannot preferentially retain old
    # decisions.
    relevant_discussions.reverse()

    def bounded_section(title: str, entries, budget: int) -> str:
        section = "\n\n".join([title, *entries])
        if len(section) <= budget:
            return section
        dropped = len(section) - budget
        return (section[:budget] +
                f"\n\n[truncated: {dropped} characters dropped from {title}]")

    # Reserve independent budgets for both evidence types. Recent summaries
    # must never be crowded out by verbose discussion bodies, and dispositions
    # must remain available to prevent already handled findings from reopening.
    summary_section = bounded_section(
        "# Recent AI review reports (newest first)", summaries, 24000
    )
    discussion_section = bounded_section(
        "# Resolvable discussion dispositions (newest first)",
        relevant_discussions,
        18000,
    )
    note_section = bounded_section(
        "# Non-resolvable finding statuses (newest first)",
        relevant_notes,
        18000,
    )
    text = "\n\n".join([
        f"# History status: summaries={len(summaries)}, latest_sha={latest_sha or 'unavailable'}, missing={','.join(missing_sections) or 'none'}",
        summary_section,
        discussion_section,
        note_section,
    ])
    with open(output, "w", encoding="utf-8") as stream:
        stream.write(text)
        stream.write("\n")
    print(latest_sha)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, urllib.error.URLError) as error:
        print(f"WARNING: cannot load previous review: {error}", file=sys.stderr)
        raise SystemExit(0)
