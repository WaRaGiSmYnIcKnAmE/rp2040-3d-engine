#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
"${CXX:-g++}" -std=c++17 -O2 -g -Wall -Wextra -Werror -I. \
    -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all \
    tests/renderer_test.cpp engine/{Fixed,Vector2,Vector3,Matrix4,Mesh,Color,Object,Camera,Renderer}.cpp -o "$bin"
"$bin"
