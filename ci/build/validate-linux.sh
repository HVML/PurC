#!/usr/bin/env bash
set -euo pipefail
mkdir -p ci-output/reports ci-output/packages

main() {
  set -euo pipefail
  [[ "${CI_RUNNER_ID:-}" == 16 ]] || {
    echo "ERROR: expected runner ID 16, got '${CI_RUNNER_ID:-unset}'" >&2
    exit 1
  }
  [[ -f /.dockerenv ]] || {
    echo "ERROR: build-test must run inside the Docker executor" >&2
    exit 1
  }
  [[ "$(uname -m)" == x86_64 ]] || {
    echo "ERROR: expected x86_64, got '$(uname -m)'" >&2
    exit 1
  }
  [[ ! -S /var/run/docker.sock ]] || {
    echo "ERROR: Docker socket must not be exposed to the build container" >&2
    exit 1
  }
  [[ "$(git rev-parse HEAD)" == "$CI_COMMIT_SHA" ]] || {
    echo "ERROR: checkout HEAD does not match CI_COMMIT_SHA" >&2
    exit 1
  }
  [[ -s /usr/local/share/hvml-ci/packages.txt ]] || {
    echo "ERROR: toolchain package manifest is missing from $CI_JOB_IMAGE" >&2
    exit 1
  }
  command -v bc >/dev/null || {
    echo "ERROR: bc is required by the spawn tests" >&2
    exit 1
  }
  command -v setpriv >/dev/null || {
    echo "ERROR: setpriv is required to run permission tests as a non-root user" >&2
    exit 1
  }
  [[ -e /usr/share/zoneinfo/UTC ]] || {
    echo "ERROR: UTC timezone data is missing" >&2
    exit 1
  }

  # GitLab clone checkout and a new job-specific directory avoid stale host builds.
  build="$CI_PROJECT_DIR/build-ci-$CI_JOB_ID"
  mkdir "$build"
  cmake -S . -B "$build" -DPORT=Linux -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DENABLE_API_TESTS=ON -DENABLE_DNSSD=OFF \
    -DENABLE_EXTDVOBJ_MATH=ON -DENABLE_EXTDVOBJ_FS=ON \
    -DENABLE_EXTDVOBJ_PY=ON -DENABLE_EXTDVOBJ_SQLITE=ON \
    -DCMAKE_INSTALL_PREFIX=/usr/local
  grep -qx 'ENABLE_API_TESTS:BOOL=ON' "$build/CMakeCache.txt"
  grep -qx 'ENABLE_DNSSD:BOOL=OFF' "$build/CMakeCache.txt"
  for feature in MATH FS PY SQLITE; do
    grep -qx "ENABLE_EXTDVOBJ_${feature}:BOOL=ON" "$build/CMakeCache.txt" || {
      echo "ERROR: ENABLE_EXTDVOBJ_${feature} is not enabled" >&2
      exit 1
    }
  done
  cp "$build/CMakeCache.txt" ci-output/
  cmake --build "$build" --parallel 2
  test -x "$build/run_all_tests.sh"
  # The Docker executor starts the job as root. PurC's system tests verify
  # access-denied behavior, so run them as the container's unprivileged user.
  chown -R 65534:65534 "$build" \
    Source/test/dvobjs/test_files Source/test/extdvobjs/test_files
  set +e
  (
    cd "$build"
    setpriv --reuid=65534 --regid=65534 --clear-groups \
      env HOME=/tmp TZ=:UTC SHOW_STDERR=1 ./run_all_tests.sh
  ) 2>&1 | tee "$CI_PROJECT_DIR/ci-output/reports/run-all-tests.log"
  test_status=${PIPESTATUS[0]}
  set -e
  python3 ci/build/run-tests.py \
    ci-output/reports/run-all-tests.log \
    ci-output/reports/junit.xml \
    "$test_status"
  test "$test_status" -eq 0

  # Stage installation without modifying the host or the container's /usr/local.
  DESTDIR="$CI_PROJECT_DIR/ci-output/stage" cmake --install "$build"
  test -n "$(find ci-output/stage -type f -print -quit)"
  package="$CI_PROJECT_DIR/ci-output/packages/purc-linux-amd64-$CI_COMMIT_SHA.tar.gz"
  tar -czf "$package" -C "$CI_PROJECT_DIR/ci-output/stage" .
  stat -c "SDK package size: %s bytes" "$package"
  (cd ci-output/packages && sha256sum *.tar.gz > SHA256SUMS)
  printf 'commit=%s\nrunner=%s\njob=%s\nimage=%s\n' \
    "$CI_COMMIT_SHA" "$CI_RUNNER_ID" "$CI_JOB_ID" "$CI_JOB_IMAGE" \
    > ci-output/packages/build-info.txt
  cp /usr/local/share/hvml-ci/packages.txt ci-output/packages/toolchain-packages.txt
}

# A normal pipeline is used instead of process substitution so Bash waits for
# tee and the archived build log always contains the final diagnostic lines.
set +e
main 2>&1 | tee ci-output/build.log
status=${PIPESTATUS[0]}
set -e
exit "$status"
