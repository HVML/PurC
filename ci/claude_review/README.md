# PurC AI review runtime

This directory contains the review scripts used by PurC's GitLab CI job. The
runtime lives in the project so the job does not clone another repository.

Project-specific review rules remain at the repository root (`AGENTS.md`,
`AI-CONTEXT.md`, and `Documents/`). The prompt deliberately reads those files
instead of carrying a second, potentially stale copy here.

The GitLab job verifies this directory against the
`CC_AI_REVIEW_TRUSTED_TREE` allowlist before exposing review credentials to
the container. Maintainers must update that value to the Git tree object ID of
this directory only as part of a reviewed runtime change.
