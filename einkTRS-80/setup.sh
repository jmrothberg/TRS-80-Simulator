#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p .deps
if [ ! -d .deps/micropython ]; then
  git clone --depth 1 --branch v1.25.0 https://github.com/micropython/micropython.git .deps/micropython
fi
test "$(git -C .deps/micropython rev-parse HEAD)" = f498a16c7db6d4b2de200b3e0856528dfe0613c3
if [ ! -d .deps/Ink-boy ]; then
  git init -q .deps/Ink-boy
  git -C .deps/Ink-boy fetch --depth 1 https://github.com/hellominecraft913-dev/Ink-boy f3b550eebc7ed350ee137c7d8a9800b4b9ba7d13
  git -C .deps/Ink-boy checkout -q --detach FETCH_HEAD
fi
test "$(git -C .deps/Ink-boy rev-parse HEAD)" = f3b550eebc7ed350ee137c7d8a9800b4b9ba7d13
if ! git -C .deps/Ink-boy apply --reverse --check "$PWD/x4-quiet-refresh.patch" 2>/dev/null; then
  git -C .deps/Ink-boy apply "$PWD/x4-quiet-refresh.patch"
fi
