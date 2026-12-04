#!/bin/bash
# Invoked under the wheel's architecture (Rosetta for Intel).
set -euo pipefail
arch=$(uname -m)
# A separate prefix excludes preinstalled ARM/Golden Gate bottles. Keep it at
# most as long as /usr/local so non-relocatable Intel bottle paths still fit.
prefix=/opt/wbrew
sudo install -d -o "$(id -un)" "$prefix"
git clone --quiet --local "$(brew --repository)" "$prefix"
export PATH="$prefix/bin:$PATH"
export HOMEBREW_FAKE_MACOS=15.0
export HOMEBREW_NO_AUTO_UPDATE=1

if [[ $arch == x86_64 ]]; then
  # Homebrew no longer routinely bottles new recipes for Intel. Start at HEAD
  # and resolve a single recipe tree whose whole runtime graph is bottled.
  # Mixing independently selected older bottles can break their dylib ABIs.
  export HOMEBREW_NO_INSTALL_FROM_API=1
  echo 'HOMEBREW_NO_INSTALL_FROM_API=1' >> "$GITHUB_ENV"
  tap="$prefix/Library/Taps/homebrew/homebrew-core"
  git clone --quiet --depth=1 https://github.com/Homebrew/homebrew-core "$tap"
  roots=$(python3 - "$WHEEL_CONFIG" <<'PY'
import shlex, sys, tomllib
with open(sys.argv[1], "rb") as f:
    hooks = tomllib.load(f)["tool"]["cibuildwheel"]["macos"]["before-all"]
print(*(p for line in hooks if line.startswith("brew install ")
        for p in shlex.split(line)[2:]), "python")
PY
  )
  read -ra packages <<< "$roots"
  while :; do
    deps=$(brew deps --union "${packages[@]}")
    # brew prints one formula name per line; names contain no whitespace.
    # shellcheck disable=SC2086
    missing=$(brew info --json=v2 --formula "${packages[@]}" $deps | jq -r '
      first(.formulae[] | select((.bottle.stable.files // {} |
        has("all") or has("sequoia") or has("sonoma") or has("ventura")) | not) |
        .ruby_source_path) // empty')
    [[ -n $missing ]] || break
    head=$(git -C "$tap" rev-parse HEAD)
    api="https://api.github.com/repos/Homebrew/homebrew-core/commits?sha=$head&path=$missing&per_page=20"
    candidate=
    for (( page=1; ; ++page )); do
      revisions=$(curl -fsSL "$api&page=$page" | jq -r '
        .[] | [.sha, .parents[0].sha, (.commit.message | split("\n")[0])] | @tsv')
      if [[ -z $revisions ]]; then
        # A newly named dependency may never have had an Intel bottle (for
        # example the newest Python minor). Re-resolve before its introduction.
        break
      fi
      while read -r rev parent subject; do
        candidate=$parent
        # A version bump can still contain the previous version's checksums
        # until Homebrew publishes the actual bottles in a separate commit.
        [[ "$subject" == *": update "*" bottle." ]] || continue
        recipe=$(curl -fsSL "https://raw.githubusercontent.com/Homebrew/homebrew-core/$rev/$missing")
        if grep -Eq '^[[:space:]]*sha256([[:space:]].*)?[[:space:]](all|sequoia|sonoma|ventura):' <<< "$recipe"; then
          candidate=$rev
          break 2
        fi
      done <<< "$revisions"
    done
    echo "Resolving the published Intel bottle for $missing at $candidate"
    git -C "$tap" fetch --quiet --depth=1 origin "${candidate:?no formula history for $missing}"
    git -C "$tap" checkout --quiet --detach FETCH_HEAD
  done
fi

brew install python
# cibuildwheel installs itself with this interpreter's pip. A venv seeds pip
# from ensurepip without relying on the bottle's global site-packages path.
driver_env="$RUNNER_TEMP/wheel-python"
"$prefix/bin/python3" -m venv "$driver_env"
"$driver_env/bin/python" -c 'import pip, platform, sys; assert platform.machine() == sys.argv[1]' "$arch"
# before-all calls unversioned python. cibuildwheel puts its per-wheel Python
# ahead of these paths later, when building and importing the extension.
printf '%s\n' "$prefix/bin" "$driver_env/bin" >> "$GITHUB_PATH"
{
  echo 'HOMEBREW_FAKE_MACOS=15.0'
  echo 'HOMEBREW_NO_AUTO_UPDATE=1'
  echo "PKG_CONFIG_PATH=$prefix/lib/pkgconfig:$prefix/share/pkgconfig"
  echo "SDKROOT=$(xcrun --sdk macosx --show-sdk-path)"
  for tool in clang clang++; do
    driver="$RUNNER_TEMP/$arch-apple-darwin-$tool"
    ln -s "$(xcrun --find "$tool")" "$driver"
    if [[ $tool == clang ]]; then echo "CC=$driver"; else echo "CXX=$driver"; fi
  done
} >> "$GITHUB_ENV"
echo "python=$driver_env/bin/python" >> "$GITHUB_OUTPUT"
