#!/bin/sh
# Sourced by the historical review job; reject invalid ranges before model calls.
case "${CC_REVIEW_BASE_SHA:-}" in
    ''|*[!0-9a-fA-F]*) echo 'ERROR: CC_REVIEW_BASE_SHA must be a full commit SHA' >&2; return 1 ;;
esac
case "${CC_REVIEW_HEAD_SHA:-}" in
    ''|*[!0-9a-fA-F]*) echo 'ERROR: CC_REVIEW_HEAD_SHA must be a full commit SHA' >&2; return 1 ;;
esac
if [ "${#CC_REVIEW_BASE_SHA}" -ne 40 ] || [ "${#CC_REVIEW_HEAD_SHA}" -ne 40 ]; then
    echo 'ERROR: review endpoints must be full 40-character commit SHAs' >&2
    return 1
fi
git cat-file -e "${CC_REVIEW_BASE_SHA}^{commit}" || return 1
git cat-file -e "${CC_REVIEW_HEAD_SHA}^{commit}" || return 1
git merge-base --is-ancestor "$CC_REVIEW_BASE_SHA" "$CC_REVIEW_HEAD_SHA" || {
    echo 'ERROR: review base is not an ancestor of review head' >&2; return 1;
}
git merge-base --is-ancestor "$CC_REVIEW_HEAD_SHA" "$CI_COMMIT_SHA" || {
    echo 'ERROR: review head is not part of this pipeline revision' >&2; return 1;
}
# Confirm diff generation works so the external runner cannot silently fall back.
git diff --stat "$CC_REVIEW_BASE_SHA" "$CC_REVIEW_HEAD_SHA" -- || return 1
export CC_EFFECTIVE_REVIEW_BASE_SHA="$CC_REVIEW_BASE_SHA"
export CC_EFFECTIVE_REVIEW_HEAD_SHA="$CC_REVIEW_HEAD_SHA"
export SKIP_PUBLISH=1
printf 'Historical AI review base: %s\nHistorical AI review head: %s\n' \
    "$CC_EFFECTIVE_REVIEW_BASE_SHA" "$CC_EFFECTIVE_REVIEW_HEAD_SHA"
printf 'base_sha=%s\nhead_sha=%s\npipeline_sha=%s\npublish_mr_comments=false\n' \
    "$CC_EFFECTIVE_REVIEW_BASE_SHA" "$CC_EFFECTIVE_REVIEW_HEAD_SHA" "$CI_COMMIT_SHA" > review-range.txt
